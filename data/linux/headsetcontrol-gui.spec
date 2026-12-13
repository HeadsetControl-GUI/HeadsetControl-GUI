Name:           headsetcontrol-gui
Version:        %{package_version}
Release:        1%{?dist}
Summary:        Graphical interface for HeadsetControl
License:        LGPL-2.1-only
URL:            https://github.com/HeadsetControl-GUI/HeadsetControl-GUI
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc-c++
BuildRequires:  make
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-linguist
BuildRequires:  desktop-file-utils
Requires:       headsetcontrol
Recommends:     qt6-qtwayland

%description
Manage settings and monitor battery status on supported USB headsets using
HeadsetControl.

%prep
%autosetup

%build
%set_build_flags
%{_qt6_qmake} HeadsetControl-GUI.pro CONFIG+=release CONFIG+=nostrip \
    "QMAKE_CFLAGS_RELEASE=$CFLAGS" \
    "QMAKE_CXXFLAGS_RELEASE=$CXXFLAGS" \
    "QMAKE_LFLAGS_RELEASE=$LDFLAGS" \
    "GUI_VERSION_VALUE=%{gui_version}"
%make_build

%install
install -Dm755 HeadsetControl-GUI %{buildroot}%{_bindir}/HeadsetControl-GUI
install -Dm644 data/linux/applications/HeadsetControl-GUI.desktop \
    %{buildroot}%{_datadir}/applications/org.headsetcontrol.HeadsetControl-GUI.desktop
install -Dm644 data/linux/icons/hicolor/256x256/apps/org.headsetcontrol.HeadsetControl-GUI.png \
    %{buildroot}%{_datadir}/icons/hicolor/256x256/apps/org.headsetcontrol.HeadsetControl-GUI.png
install -Dm644 data/linux/org.headsetcontrol.HeadsetControl-GUI.metainfo.xml \
    %{buildroot}%{_metainfodir}/org.headsetcontrol.HeadsetControl-GUI.metainfo.xml

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/org.headsetcontrol.HeadsetControl-GUI.desktop

%files
%license LICENSE
%doc README.md
%{_bindir}/HeadsetControl-GUI
%{_datadir}/applications/org.headsetcontrol.HeadsetControl-GUI.desktop
%{_datadir}/icons/hicolor/256x256/apps/org.headsetcontrol.HeadsetControl-GUI.png
%{_metainfodir}/org.headsetcontrol.HeadsetControl-GUI.metainfo.xml
