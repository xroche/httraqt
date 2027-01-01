// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef TESTPERMS_H
#define TESTPERMS_H

#include <QFileInfo>
#include <QString>

/// The rw-r--r-- mode, which lets others read a file.
inline const QFileDevice::Permissions sharedMode = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup
                                                   | QFileDevice::ReadOther;

/// Does @p path exist with no right for its group or for others?
inline bool isPrivate(const QString &path)
{
    const QFileDevice::Permissions others = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
                                            | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
    return QFileInfo::exists(path) && (QFileInfo(path).permissions() & others) == 0;
}

#ifdef Q_OS_WIN
#include <QByteArray>
#include <QDir>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>

/// The SID of the user who runs the test, in SDDL form, or empty.
inline QString currentUserSid()
{
    HANDLE token = nullptr;
    QString result;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return result;
    }

    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    QByteArray buf(int(size), 0);
    LPWSTR sid = nullptr;

    if (size > 0 && GetTokenInformation(token, TokenUser, buf.data(), size, &size)
            && ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER *>(buf.data())->User.Sid, &sid)) {
        result = QString::fromWCharArray(sid);
        LocalFree(sid);
    }

    CloseHandle(token);
    return result;
}

/// Replaces the ACL of @p path with the protected DACL @p sddl, in SDDL form.
inline bool setAcl(const QString &path, const QString &sddl)
{
    PSECURITY_DESCRIPTOR sd = nullptr;
    PACL dacl = nullptr;
    BOOL present = FALSE;
    BOOL defaulted = FALSE;

    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(reinterpret_cast<LPCWSTR>(sddl.utf16()), SDDL_REVISION_1, &sd, nullptr)) {
        return false;
    }

    const QString native = QDir::toNativeSeparators(path);
    const bool ok = GetSecurityDescriptorDacl(sd, &present, &dacl, &defaulted) && present
                    && SetNamedSecurityInfoW(const_cast<LPWSTR>(reinterpret_cast<LPCWSTR>(native.utf16())), SE_FILE_OBJECT,
                                             DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, nullptr, nullptr,
                                             dacl, nullptr) == ERROR_SUCCESS;
    LocalFree(sd);
    return ok;
}

/// Gives the folder @p dir an ACL that lets Everyone read what is created in it, as a shared base path may.
inline bool shareWithEveryone(const QString &dir)
{
    return setAcl(dir, "D:P(A;OICI;FA;;;" + currentUserSid() + ")(A;OICI;FR;;;WD)");
}

/// Can no one but the user, SYSTEM and Administrators read @p path? A missing DACL lets everyone in.
inline bool onlyOwnerReads(const QString &path)
{
    const QString native = QDir::toNativeSeparators(path);
    PSECURITY_DESCRIPTOR sd = nullptr;
    PACL dacl = nullptr;

    if (GetNamedSecurityInfoW(reinterpret_cast<LPCWSTR>(native.utf16()), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr,
                              nullptr, &dacl, nullptr, &sd) != ERROR_SUCCESS) {
        return false;
    }

    PSID user = nullptr;
    bool ok = dacl != nullptr && ConvertStringSidToSidW(reinterpret_cast<LPCWSTR>(currentUserSid().utf16()), &user);
    const ACCESS_MASK read = FILE_READ_DATA | GENERIC_READ | GENERIC_ALL;

    for (DWORD i = 0; ok && i < dacl->AceCount; i++) {
        void *entry = nullptr;

        if (!GetAce(dacl, i, &entry)) {
            ok = false;
            break;
        }

        const ACE_HEADER *header = static_cast<const ACE_HEADER *>(entry);

        if (header->AceType != ACCESS_ALLOWED_ACE_TYPE || (header->AceFlags & INHERIT_ONLY_ACE)) {
            continue;
        }

        const ACCESS_ALLOWED_ACE *ace = static_cast<const ACCESS_ALLOWED_ACE *>(entry);
        PSID sid = const_cast<DWORD *>(&ace->SidStart);

        if ((ace->Mask & read) && !EqualSid(sid, user) && !IsWellKnownSid(sid, WinLocalSystemSid)
                && !IsWellKnownSid(sid, WinBuiltinAdministratorsSid)) {
            ok = false;
        }
    }

    LocalFree(user);
    LocalFree(sd);
    return ok;
}
#endif

#endif
