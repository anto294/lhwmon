# Fedora package of lhwmon, built by .github/workflows/build.yml.
#
# Local build, from a source tarball named like GitHub's:
#   rpmbuild -ba packaging/rpm/lhwmon.spec
# A CI build between releases passes --define "snapshot git<date>.<commit>".

%global app_id io.github.anto294.lhwmon

Name:           lhwmon
Version:        0.6.0
Release:        1%{?snapshot:.%{snapshot}}%{?dist}
Summary:        Hardware monitor: sensors, fans and system information

License:        GPL-3.0-or-later AND GPL-2.0-or-later AND CC0-1.0
URL:            https://github.com/anto294/lhwmon
Source0:        %{url}/archive/v%{version}/%{name}-%{version}.tar.gz

ExcludeArch:    %{ix86}

BuildRequires:  cmake >= 3.20
BuildRequires:  ninja-build
BuildRequires:  gcc-c++
BuildRequires:  qt6-qtbase-devel >= 6.4
BuildRequires:  qt6-qtsvg-devel
BuildRequires:  qt6-qttools-devel
BuildRequires:  qt6-linguist
BuildRequires:  desktop-file-utils
BuildRequires:  appstream

Requires:       hicolor-icon-theme
Recommends:     polkit
Recommends:     hwdata
Recommends:     qt6-qtwayland

%description
lhwmon shows what is inside the computer and how it is doing right now:
processor, motherboard, memory, graphics, storage and network at a glance,
and every hardware sensor the kernel exposes (temperatures, fans, voltages,
power) with live values, minimum, maximum, average and history.

It also logs sensors to CSV, raises alerts, controls fans with curves,
checks drive health, runs stability tests and benchmarks, writes reports
and serves its readings over HTTP for remote monitoring.

The window never runs as root: fan control and root-only sensors go
through a small helper that asks for the administrator password first.

%prep
%autosetup -p1

%build
%cmake -G Ninja -DCMAKE_BUILD_TYPE=Release
%cmake_build

%install
%cmake_install

%check
%ctest
desktop-file-validate %{buildroot}%{_datadir}/applications/%{app_id}.desktop
appstreamcli validate --no-net %{buildroot}%{_metainfodir}/%{app_id}.metainfo.xml

%files
%license LICENSE
%doc README.md CHANGELOG.md
%{_bindir}/lhwmon
%{_mandir}/man1/lhwmon.1*
%{_libexecdir}/lhwmon-helper
%{_datadir}/applications/%{app_id}.desktop
%{_metainfodir}/%{app_id}.metainfo.xml
%{_datadir}/icons/hicolor/*/apps/%{app_id}.*
%{_datadir}/polkit-1/actions/%{app_id}.policy

%changelog
* Wed Dec 09 2026 anto294 <10341813+anto294@users.noreply.github.com> - 0.6.0-1
- New upstream release

* Tue Dec 08 2026 anto294 <10341813+anto294@users.noreply.github.com> - 0.5.0-1
- New upstream release
