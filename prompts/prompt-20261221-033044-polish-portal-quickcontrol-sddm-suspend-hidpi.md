# Pane Compositor 버그 수정 및 기능 다듬기

## 확정된 사용자 요구사항 및 결정 사항

1. **`xdg-desktop-portal` 통합**
   - `xdg-desktop-portal-wlr`를 최우선으로 사용하고(`ScreenCast`, `Screenshot`), `wlr`이 구현하지 않는 인터페이스(`FileChooser`, `AppChooser`, `Print` 등)는 `xdg-desktop-portal-kde`로 넘긴다(`default=wlr;kde`).
   - `org.freedesktop.impl.portal.Settings`(`org.freedesktop.appearance`: `color-scheme`, `accent-color`)는 Pane 자체 포털 구현(`pane-settings-daemon` 또는 전용 백엔드)을 우선 제공하고 `kde`로 폴백(`org.freedesktop.impl.portal.Settings=pane;kde`).
   - 컴포지터 시작 시 `XDG_CURRENT_DESKTOP=Pane`, `XDG_SESSION_TYPE=wayland` 등을 설정하고 `dbus-update-activation-environment` / `systemctl --user import-environment`로 D-Bus/systemd 활성화 환경에 전파한다.
   - `xdg-desktop-portal-wlr`이 화면 캡처·화면 공유를 수행할 수 있도록 컴포지터에 `ext-image-copy-capture-v1` + `ext-image-capture-source-v1` (및 `xdg-desktop-portal-wlr`의 `wlr-screencopy-unstable-v1` 접근) 프로토콜을 제공한다.
2. **QuickControl 디자인 수정**
   - `shell/ui/ControlPanel.qml`: `Auto Rotate` 버튼은 기존 단순 텍스트 버튼 형태를 유지하되, 같은 행의 `Keyboard`(`ConnectivityTile`) 높이에 맞춰 세로로 채운다(`Layout.fillHeight: true`).
   - `shell/ui/TopBar.qml`: 알림 카운트 원(`NotificationIndicator`)을 `controlsButton` 내부로 포함하여, Quick Controls 터치/호버/클릭 시 알림 원도 함께 하이라이트되고 클릭 영역에 포함되도록 한다.
3. **배터리 퍼센트 표시 옵션**
   - 설정 앱 **`Power` 페이지**에 토글 스위치 추가, **기본값 켬(ON)**.
   - 데몬(`org.pane.Settings.Power` 또는 `Shell` 경로 일관성 유지 — Power 페이지에서 다루므로 `PowerService`의 `show_battery_percentage` 또는 `ShellService` 연동, `PowerService`에서 제공하면 `PowerDetail.qml`의 `powerClient`로 바로 제어 가능하고 `BatteryControl`과도 일관됨) -> 셸 `TopBar.qml`에서 배터리 아이콘 옆에 퍼센트 숫자 표시(`Math.round(percentage)%`).
4. **SDDM 설치/등록 및 제거 스크립트**
   - 기본 설치 경로는 `/opt/pane-compositor`, 옵션/대체 경로로 `/usr/local` 설치 지원.
   - SDDM Wayland 세션 파일 `/usr/local/share/wayland-sessions/pane-compositor.desktop` 등록, 세션 래퍼 스크립트(`pane-session`), PAM 파일(`/etc/pam.d/pane-lockscreen`), 포털 설정(`/usr/local/share/xdg-desktop-portal/pane-portals.conf`, `/usr/local/share/xdg-desktop-portal/portals/pane.portal`) 설치.
   - `/opt/pane-compositor` 및 `/usr/local` 설치물과 SDDM/PAM/포털 등록 파일을 모두 깔끔하게 제거하는 `uninstall.sh` 스크립트 제공.
5. **자동 절전 기능 (화면 꺼지고 n분간 입력 없을 시)**
   - `idle-inhibit` 프로토콜은 이번 범위에서 제외.
   - 전원 버튼 또는 자동 화면끄기로 모든 화면이 꺼진 뒤 지정된 시간(안 함 / 1·2·5·10·15·30·60분, 기본 안 함) 동안 입력이 없으면 `org.freedesktop.login1.Manager.Suspend(false)` 호출.
   - 화면이 다시 켜지거나 VT 전환으로 세션이 비활성화되면 타이머 해제.
   - `PowerManager`, `PowerDbus`, `PowerClient`, `PowerService`, `PowerSettingsClient`, `PowerDetail.qml`에 추가.
6. **HiDPI 기능 및 설정**
   - 버그 수정:
     - `shell/src/BarScreens.cpp`: `TopBar` 너비 계산 시 `info.width`/`info.height`를 `info.scale`로 나눈 논리 너비를 사용하도록 수정.
     - `compositor/src/Cursor.cpp` & `Output.cpp`: 출력 추가 및 배율 변경 시 `wlr_xcursor_manager_load(xcursorManager_, output->scale)` 호출하여 HiDPI 커서 선명하게 표시.
     - `compositor/src/XwaylandManager.cpp`: X11 앱 네이티브 스케일링(`scaleApps == false`) 시 X11 루트 창의 `RESOURCE_MANAGER` 속성에 `Xft.dpi: <96 * scale>` 설정(및 `scaleApps == true` 시 96 DPI로 복원).
   - EDID 물리 크기(`phys_width`, `phys_height`) 기반 자동 HiDPI 배율 감지 기능 및 Display 설정(`auto_hidpi` 토글 + 권장 배율 표시 + 세밀한 배율 선택 및 X11 확대 옵션 보완).

## 구현 단계

1. 공식 문서 확인 (`portals.conf`, `org.freedesktop.impl.portal.Settings`, wlroots `ext-image-copy-capture-v1`, xcb `RESOURCE_MANAGER`, SDDM session).
2. QuickControl (`ControlPanel.qml`, `TopBar.qml`) 수정 및 테스트.
3. 배터리 퍼센트 표시 옵션 (`PowerService`, `PowerSettingsClient`, `PowerDetail.qml`, `BatteryControl` / `TopBar.qml`) 구현 및 테스트.
4. 자동 절전 기능 (`PowerManager`, `PowerDbus`, `PowerClient`, `PowerService`, `PowerSettingsClient`, `PowerDetail.qml`) 구현 및 테스트.
5. HiDPI 수정 및 설정 (`BarScreens`, `Cursor`, `Output`, `XwaylandManager`, `DisplayConfig`/`DisplayDbus`/`DisplayService`/`MonitorForm.qml`, 자동 배율 계산) 구현 및 테스트.
6. `xdg-desktop-portal` 통합 (`Server.cpp` 환경 전파 및 캡처 프로토콜, `pane-settings-daemon`의 `org.freedesktop.impl.portal.Settings` 구현, `pane.portal` / `pane-portals.conf` / D-Bus 서비스 파일).
7. SDDM 설치/등록 및 제거 스크립트(`scripts/install.sh`, `scripts/uninstall.sh`, `packaging/` 리소스, `CMakeLists.txt` install 규칙).
8. 전체 빌드 및 `ctest` 실행·검증.
