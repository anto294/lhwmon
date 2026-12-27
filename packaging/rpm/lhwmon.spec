# Fedora and openSUSE package of lhwmon, built by .github/workflows/build.yml.
#
# Local build, from a source tarball named like GitHub's:
#   rpmbuild -ba packaging/rpm/lhwmon.spec
# A CI build between releases passes --define "snapshot git<date>.<commit>".

%global app_id io.github.anto294.lhwmon
# Fedora defines it; openSUSE does not.
%{!?_metainfodir:%global _metainfodir %{_datadir}/metainfo}

Name:           lhwmon
Version:        0.11.1
Release:        1%{?snapshot:.%{snapshot}}%{?dist}
Summary:        Hardware monitor: sensors, fans and system information

License:        GPL-3.0-or-later AND GPL-2.0-or-later AND CC0-1.0
URL:            https://github.com/anto294/lhwmon
Source0:        %{url}/archive/v%{version}/%{name}-%{version}.tar.gz

ExcludeArch:    %{ix86}

BuildRequires:  cmake >= 3.20
BuildRequires:  gcc-c++
BuildRequires:  desktop-file-utils
%if 0%{?suse_version}
BuildRequires:  ninja
BuildRequires:  qt6-base-devel >= 6.4
BuildRequires:  qt6-svg-devel
BuildRequires:  qt6-linguist-devel
BuildRequires:  AppStream
%else
BuildRequires:  ninja-build
BuildRequires:  qt6-qtbase-devel >= 6.4
BuildRequires:  qt6-qtsvg-devel
BuildRequires:  qt6-qttools-devel
BuildRequires:  qt6-linguist
BuildRequires:  appstream
%endif

Requires:       hicolor-icon-theme
Recommends:     polkit
Recommends:     hwdata
%if 0%{?suse_version}
Recommends:     qt6-wayland
# https, for the check for updates.
Recommends:     qt6-network-tls
%else
Recommends:     qt6-qtwayland
%endif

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
%if 0%{?suse_version}
# openSUSE's own cmake macros take the generator from elsewhere.
export CXXFLAGS="%{optflags}"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=%{_prefix} -DCMAKE_INSTALL_LIBEXECDIR=%{_libexecdir}
cmake --build build
%else
%cmake -G Ninja -DCMAKE_BUILD_TYPE=Release
%cmake_build
%endif

%install
%if 0%{?suse_version}
DESTDIR=%{buildroot} cmake --install build
%else
%cmake_install
%endif

%check
%if 0%{?suse_version}
ctest --test-dir build --output-on-failure
%else
%ctest
%endif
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
* Mon Dec 28 2026 anto294 <10341813+anto294@users.noreply.github.com> - 0.11.1-1
- New upstream release

* Sun Dec 27 2026 anto294 <10341813+anto294@users.noreply.github.com> - 0.11.0-1
- New upstream release

* Sun Dec 27 2026 anto294 <10341813+anto294@users.noreply.github.com> - 0.10.0-1
- New upstream release

* Sat Dec 26 2026 anto294 <10341813+anto294@users.noreply.github.com> - 0.9.1-1
- New upstream release

* Sat Dec 26 2026 anto294 <10341813+anto294@users.noreply.github.com> - 0.9.0-1
- New upstream release

* Thu Dec 17 2026 anto294 <10341813+anto294@users.noreply.github.com> - 0.8.1-1
- New upstream release

* Wed Dec 16 2026 anto294 <10341813+anto294@users.noreply.github.com> - 0.8.0-1
- New upstream release

* Wed Dec 16 2026 anto294 <10341813+anto294@users.noreply.github.com> - 0.7.0-1
- New upstream release

* Wed Dec 09 2026 anto294 <10341813+anto294@users.noreply.github.com> - 0.6.0-1
- New upstream release

* Tue Dec 08 2026 anto294 <10341813+anto294@users.noreply.github.com> - 0.5.0-1
- New upstream release
