Name:       flatpak-runner

%{!?qtc_qmake:%define qtc_qmake %qmake}
%{!?qtc_qmake5:%define qtc_qmake5 %qmake5}
%{!?qtc_make:%define qtc_make make}
%{?qtc_builddir:%define _builddir %qtc_builddir}
Summary:    Flatpak runner
Version:    0.9.0
Release:    1
Group:      Qt/Qt
License:    BSD-3
URL:        https://github.com/rinigus/flatpak-runner
Source0:    %{name}-%{version}.tar.bz2
Requires:   sailfishsilica-qt5 >= 0.10.9
Requires:   rsync
Requires:   flatpak
Requires:   xdg-desktop-portal > 0.10
Requires:   pyotherside-qml-plugin-python3-qt5 >= 1.5.1
Requires:   %{name}-icon = %{version}-%{release}
BuildRequires:  pkgconfig(sailfishapp) >= 1.0.2
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5Gui)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  pkgconfig(Qt5Compositor) >= 5.6.0
BuildRequires:  pkgconfig(Qt5DBus)
BuildRequires:  qt5-qttools-linguist

%description
Wrapper for running Flatpak apps on Sailfish.

%package icon
Summary:    Sailfish launcher icons for Flatpak apps
Requires:   qt5-qtsvg-plugin-imageformat-svg

%description icon
Command line tool that puts Flatpak application icons into the Sailfish
launcher shape, as Android App Support does for Android apps. Used by
flatpak-runner for the launchers it generates, and usable on its own for
hand-written launchers.


%prep
%setup -q -n %{name}-%{version}

%build
%qtc_qmake5 ARCH=%{_arch} VERSION='%{version}-%{release}'
%qtc_make %{?_smp_mflags}
(cd tools/flatpak-runner-icon && %qtc_qmake5 && %qtc_make %{?_smp_mflags})

%install
rm -rf %{buildroot}
%qmake5_install
make -C tools/flatpak-runner-icon install INSTALL_ROOT=%{buildroot}

chmod 755 %{buildroot}/%{_datadir}/%{name}/scripts/flatpak-extension-hybris
chmod 755 %{buildroot}/%{_datadir}/%{name}/scripts/flatpak-extension-hybris-aarch64

desktop-file-install --delete-original       \
  --dir %{buildroot}%{_datadir}/applications             \
   %{buildroot}%{_datadir}/applications/*.desktop

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
%{_datadir}/%{name}/translations

%files icon
%defattr(-,root,root,-)
%{_bindir}/%{name}-icon
