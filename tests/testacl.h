// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

// Windows ACL checks for the owner-only files.
#ifndef TESTACL_H
#define TESTACL_H

#include <QtGlobal>

#ifdef Q_OS_WIN
#include <QString>
#include <QByteArray>
#include <QDir>
#include <string>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>

/// Returns the test user's SID as a string, or empty.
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

/// Returns @p path in the \\?\ form, which has no 260-character limit.
inline std::wstring aclPath(const QString &path)
{
    const QString abs = QDir::toNativeSeparators(QDir::cleanPath(QDir(path).absolutePath()));
    return (abs.startsWith(QLatin1String("\\\\")) ? QString("\\\\?\\UNC" + abs.mid(1)) : QString("\\\\?\\" + abs)).toStdWString();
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

    std::wstring native = aclPath(path);
    const bool ok = GetSecurityDescriptorDacl(sd, &present, &dacl, &defaulted) && present
                    && SetNamedSecurityInfoW(native.data(), SE_FILE_OBJECT,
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

/// Does the user read @p path, with no one but SYSTEM and Administrators able to read it or change its rights? A missing DACL lets
/// everyone in.
inline bool onlyOwnerReads(const QString &path)
{
    PSECURITY_DESCRIPTOR sd = nullptr;
    PACL dacl = nullptr;

    if (GetNamedSecurityInfoW(aclPath(path).c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr,
                              nullptr, &dacl, nullptr, &sd) != ERROR_SUCCESS) {
        return false;
    }

    PSID user = nullptr;
    bool ok = dacl != nullptr && ConvertStringSidToSidW(reinterpret_cast<LPCWSTR>(currentUserSid().utf16()), &user);
    const ACCESS_MASK read = FILE_READ_DATA | GENERIC_READ | GENERIC_ALL;
    const ACCESS_MASK others = read | FILE_WRITE_DATA | WRITE_DAC | WRITE_OWNER | GENERIC_WRITE;
    bool userReads = false;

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

        if (EqualSid(sid, user)) {
            userReads = userReads || (ace->Mask & read);
        } else if ((ace->Mask & others) && !IsWellKnownSid(sid, WinLocalSystemSid)
                   && !IsWellKnownSid(sid, WinBuiltinAdministratorsSid)) {
            ok = false;
        }
    }

    LocalFree(user);
    LocalFree(sd);
    return ok && userReads;
}
#endif

#endif
