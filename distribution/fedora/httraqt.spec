# SPDX-License-Identifier: GPL-3.0-or-later
# Reference spec, built by CI against Fedora's own checks.
%bcond login_browser 1

Name:           httraqt
Version:        3.53.0
Release:        1%{?dist}
Summary:        Qt graphical interface for the HTTrack website copier
License:        GPL-3.0-only
URL:            https://github.com/xroche/httraqt
Source0:        %{url}/archive/v%{version}/%{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  cmake(Qt6Widgets)
BuildRequires:  cmake(Qt6Network)
BuildRequires:  cmake(Qt6DBus)
BuildRequires:  cmake(Qt6Test)
%if %{with login_browser}
BuildRequires:  cmake(Qt6WebEngineWidgets)
%endif
BuildRequires:  pkgconfig(libhttrack) >= 3.53
BuildRequires:  desktop-file-utils
BuildRequires:  libappstream-glib
BuildRequires:  dbus-daemon
# The soname alone would accept an older engine.
Requires:       httrack%{?_isa} >= 3.53
Requires:       hicolor-icon-theme
# Qt's own buttons and dialogs stay English without it.
Recommends:     qt6-qttranslations

%description
HTTraQt copies websites to a local folder for offline browsing. It is a Qt
interface to the HTTrack engine and follows the layout of WinHTTrack.

%prep
%autosetup

%build
%cmake -DHTTRAQT_VERSION_LABEL= -DHTTRAQT_LOGIN_BROWSER=%{?with_login_browser:ON}%{!?with_login_browser:OFF}
%cmake_build

%install
%cmake_install

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/%{name}.desktop
appstream-util validate-relax --nonet %{buildroot}%{_metainfodir}/io.github.xroche.%{name}.metainfo.xml
%ctest

%files
%license LICENSE COPYRIGHT
%doc README README.md NEWS.md
%{_bindir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.*
%{_datadir}/icons/hicolor/symbolic/apps/%{name}-symbolic.svg
%{_datadir}/mime/packages/%{name}.xml
%{_metainfodir}/io.github.xroche.%{name}.metainfo.xml
%{_mandir}/man1/%{name}.1*

%changelog
* Sat Dec 26 2026 Xavier Roche <roche@httrack.com> - 3.53.0-1
- Reference spec for CI
