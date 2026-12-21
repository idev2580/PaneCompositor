# 구현 노트: Portal, QuickControl, 배터리 퍼센트, SDDM 설치, 자동 절전, HiDPI

- 관련 요청: [prompt-20261221-033044-polish-portal-quickcontrol-sddm-suspend-hidpi.md](../../prompts/prompt-20261221-033044-polish-portal-quickcontrol-sddm-suspend-hidpi.md)
- 작성일: 2026-12-21

## 사용자 결정 요약

1. **`xdg-desktop-portal`**: `xdg-desktop-portal-wlr`를 최우선으로 사용하고(`ScreenCast`, `Screenshot`), `wlr`이 구현하지 않는 인터페이스(`FileChooser`, `AppChooser`, `Print` 등)는 `xdg-desktop-portal-kde`로 넘긴다(`default=wlr;kde;gtk`). `org.freedesktop.impl.portal.Settings`는 Pane 자체 구현을 우선 사용한다(`pane;kde;gtk`).
2. **QuickControl 디자인**:
   - `ControlPanel.qml`의 `Auto Rotate`는 단순 텍스트 버튼 형태를 유지하고, 같은 행의 `Keyboard` 타일 높이에 맞춰 세로로 채운다.
   - `TopBar.qml`에서 알림 카운트 원(`NotificationIndicator`)을 `controlsButton` 내부로 포함해 터치/호버/클릭 하이라이트 영역에 함께 들어가게 한다.
3. **배터리 퍼센트 표시**: 설정 앱 **Power** 페이지에 옵션을 두고 기본값은 **켬(ON)**으로 한다.
4. **SDDM 설치/등록 및 제거**: 기본 설치 경로는 `/opt/pane-compositor`, 불가하거나 옵션 지정 시 `/usr/local`을 지원한다. `/opt`와 `/usr/local` 양쪽 설치물과 등록 파일을 모두 제거하는 스크립트를 함께 제공한다.
5. **자동 절전**: 화면이 꺼진 뒤 n분간 입력이 없으면 `systemd-logind` `Suspend`를 호출한다(`idle-inhibit` 프로토콜은 이번 범위에서 제외).
6. **HiDPI**: 기존 배율 버그 수정(`TopBar` 논리 너비, 커서 배율, Xwayland `Xft.dpi`) + EDID 물리 크기 기반 자동 HiDPI 배율 감지 옵션 + 모니터별 배율/X11 확대 설정 보완.

---

## 1. `xdg-desktop-portal` 통합

### 구현 내용
- **세션 환경 전파 ([PortalEnvironment.cpp](../../compositor/src/PortalEnvironment.cpp), [Server.cpp](../../compositor/src/Server.cpp))**:
  - `Server::run()`에서 `WAYLAND_DISPLAY`, `GDK_BACKEND=wayland`, `DISPLAY` 설정 직후 `PortalEnvironment::configure(hasSession())`를 호출한다.
  - `XDG_SESSION_TYPE=wayland`와 `XDG_CURRENT_DESKTOP=Pane`을 설정한다.
  - 실제 seat 세션(`hasSession() == true`, SDDM/TTY 실행)이거나 `PANE_PORTAL_SYNC_ENV=1`이 명시된 경우에만 `dbus-update-activation-environment --systemd` (실패 시 `systemctl --user import-environment`)로 `WAYLAND_DISPLAY`, `XDG_CURRENT_DESKTOP`, `XDG_SESSION_TYPE`, `DISPLAY`를 전파한다. 중첩·headless 실행 시 호스트 데스크톱 세션을 덮어쓰지 않도록 보호한다.
- **캡처 프로토콜 확장 ([Server.cpp](../../compositor/src/Server.cpp), [ScreencopyAccess.cpp](../../compositor/src/ScreencopyAccess.cpp))**:
  - wlroots 0.20의 `wlr_ext_image_copy_capture_manager_v1_create(display_, 1)`와 `wlr_ext_output_image_capture_source_manager_v1_create(display_, 1)`를 추가했다.
  - `ScreencopyAccess`가 `wlr_screencopy_manager_v1`, `wlr_ext_image_copy_capture_manager_v1`, `wlr_ext_output_image_capture_source_manager_v1` 세 글로벌을 함께 보호하며, 내부 `grim` 프로세스 외에 `wl_client_get_credentials` + `/proc/<pid>/exe` 검사로 동일 UID의 `xdg-desktop-portal-wlr`에만 접근을 허용한다.
- **Pane Settings 포털 백엔드 ([PortalSettingsService.cpp](../../settings-daemon/src/PortalSettingsService.cpp), [Daemon.cpp](../../settings-daemon/src/Daemon.cpp))**:
  - `pane-settings-daemon`이 세션 버스에서 `org.freedesktop.impl.portal.desktop.pane` 이름을 소유하고 `/org/freedesktop/portal/desktop`에 `org.freedesktop.impl.portal.Settings` (버전 `1`)를 노출한다.
  - `ReadAll(as) → a{sa{sv}}`, `Read(ss) → v`, `SettingChanged(ssv)`를 구현해 `org.freedesktop.appearance`의 `color-scheme`(`1`=dark, `2`=light)과 `accent-color`(`(ddd)` sRGB, `Theme.qml`의 `#7c3aed`/`#2563eb`와 일치)를 `ShellService` 변경과 실시간 동기화한다.
- **포털 설정 파일**:
  - [pane-portals.conf](../../packaging/xdg-desktop-portal/pane-portals.conf): `default=wlr;kde;gtk`, `org.freedesktop.impl.portal.Settings=pane;kde;gtk`
  - [pane.portal](../../packaging/xdg-desktop-portal/portals/pane.portal): `UseIn=Pane;`, `Interfaces=org.freedesktop.impl.portal.Settings;`
  - [org.freedesktop.impl.portal.desktop.pane.service.in](../../packaging/dbus-1/services/org.freedesktop.impl.portal.desktop.pane.service.in): D-Bus 활성화 파일.

### 주의사항
- 화면 공유/스크린샷 포털(`ScreenCast`/`Screenshot`)을 실제로 사용하려면 런타임에 `xdg-desktop-portal-wlr` 패키지가 설치되어 있어야 한다(예: `sudo zypper install xdg-desktop-portal-wlr`). 미설치 시 `scripts/install.sh`가 안내 메시지를 출력한다.

---

## 2. QuickControl 및 상단바 UI 수정

- **[ControlPanel.qml](../../shell/ui/ControlPanel.qml)**:
  - `autoRotateToggle`에 `Layout.fillHeight: true`를 추가하고, 부모 `GridLayout`에 `Layout.fillHeight: false`를 명시했다.
  - Qt Quick `ColumnLayout` 내부의 `GridLayout`은 자식에 `Layout.fillHeight: true`가 하나라도 있으면 기본적으로 그리드 전체가 남는 세로 공간을 채우려 하므로, `GridLayout` 자체에 `Layout.fillHeight: false`를 두어 각 행은 자연 높이를 유지하고 `autoRotateToggle`만 2행(`Keyboard` 타일 높이)에 정확히 맞춰지도록 했다.
- **[TopBar.qml](../../shell/ui/TopBar.qml)**:
  - `barRightGroup`에서 `controlsButton` 바깥 형제로 있던 `NotificationIndicator`를 `controlsButton`의 `contentItem: RowLayout` 첫 번째 자식으로 옮겼다. 알림 카운트 원을 터치/클릭해도 제어 패널이 열리며 하이라이트 영역에도 포함된다.

---

## 3. 배터리 퍼센트 표시 옵션

- **저장/D-Bus**: `display-settings.json`의 `"power"` 섹션에 `"show_battery_percentage"` (bool, 기본값 `true`)를 저장한다.
  - [SettingsStore.cpp](../../settings-daemon/src/SettingsStore.cpp) `powerToMap()`에서 로드/저장 처리.
  - [PowerService.cpp](../../settings-daemon/src/PowerService.cpp): `GetShowBatteryPercentage() → b`, `SetShowBatteryPercentage(b) → b`, `ShowBatteryPercentageChanged()`.
- **설정 앱**: [PowerSettingsClient.cpp](../../settings-application/src/PowerSettingsClient.cpp)와 [PowerDetail.qml](../../settings-application/ui/PowerDetail.qml)의 `Battery` 섹션에 `Show battery percentage in top bar` 스위치를 추가했다.
- **셸**: [BatteryControl.cpp](../../shell/src/BatteryControl.cpp)가 `org.pane.Settings.Power`의 `GetShowBatteryPercentage`와 `ShowBatteryPercentageChanged`를 구독하고, [TopBar.qml](../../shell/ui/TopBar.qml)이 `BatteryIcon` 옆에 `Math.round(bar.battery.percentage) + "%"` 라벨(`batteryPercentageLabel`)을 표시한다.

---

## 4. 자동 절전 (화면 꺼진 뒤 n분 무입력 시)

- **비동기 Suspend 호출 ([SleepLock.cpp](../../compositor/src/SleepLock.cpp), [Server.cpp](../../compositor/src/Server.cpp))**:
  - `SleepLock::suspend()`가 이미 이벤트 루프에 연결된 시스템 `sd_bus`에서 `org.freedesktop.login1.Manager.Suspend(false)`를 **비동기**로 호출한다. 동기 호출을 쓰면 컴포지터 이벤트 루프가 막혀 `SleepLock` 자체가 `PrepareForSleep(true)`를 처리하지 못하는 교착이 생기므로 비동기 호출이 필수다.
  - `Server::suspendSystem()`은 `hasSession()`이 `false`(중첩/headless)일 때 호스트를 절전하지 않고 로그만 남긴다.
- **타이머 동작 ([PowerManager.cpp](../../compositor/src/PowerManager.cpp), [PowerDbus.cpp](../../compositor/src/PowerDbus.cpp))**:
  - `setScreenOff(true)` 시점의 `CLOCK_MONOTONIC` 시각(`screenOffSince_`)을 기록하고 `autoSuspendTimeout_` 타이머를 건다.
  - 입력으로 화면이 켜지거나(`setScreenOff(false)`), 세션이 비활성화(VT 전환)되거나, 타임아웃을 `0`으로 바꾸면 타이머를 해제한다.
  - `org.pane.Compositor.Power`에 `GetAutoSuspendTimeout() → u`, `SetAutoSuspendTimeout(u) → b` 추가.
- **데몬·설정 앱**: [PowerClient.cpp](../../settings-daemon/src/PowerClient.cpp), [PowerService.cpp](../../settings-daemon/src/PowerService.cpp), [PowerSettingsClient.cpp](../../settings-application/src/PowerSettingsClient.cpp), [PowerDetail.qml](../../settings-application/ui/PowerDetail.qml)에 `auto_suspend_timeout`(안 함 / 1·2·5·10·15·30·60분, 기본 안 함)을 연결했다.

---

## 5. HiDPI 버그 수정 및 설정 추가

- **상단바 논리 너비 수정 ([BarScreens.cpp](../../shell/src/BarScreens.cpp))**:
  - `GetOutput`에서 받은 물리 해상도(`width`/`height`)를 그대로 `TopBar` 너비로 쓰던 버그를 수정했다. `effectiveLogicalWidth(width, height, transform, scale)`로 `scale`을 나눈 논리 너비를 계산한다.
- **출력별 커서 배율 로드 ([Cursor.cpp](../../compositor/src/Cursor.cpp), [Output.cpp](../../compositor/src/Output.cpp))**:
  - `Cursor::loadScale(float scale)`를 추가해 출력 초기화, 배율 적용(`Output::apply`), 화면 복귀(`Output::setScreenOff(false)`) 시 `wlr_xcursor_manager_load(xcursorManager_, scale)`를 호출한다.
- **Xwayland `Xft.dpi` 동기화 ([XwaylandManager.cpp](../../compositor/src/XwaylandManager.cpp))**:
  - `handleReady()`와 `applyScale()`에서 XCB로 X11 루트 창의 `RESOURCE_MANAGER` 속성을 읽어 기존 `Xft.dpi:` 항목을 갱신(`96 * scale_`)한다. `scaleApps == false`(안 키움)일 때 HiDPI 대응 X11 앱이 선명하고 알맞은 크기로 그려지며, `scaleApps == true`(키움)일 때는 `96` DPI로 유지해 이중 확대를 막는다.
- **EDID 기반 자동 HiDPI 감지 및 설정 ([HiDpiScale.cpp](../../settings-daemon/src/HiDpiScale.cpp), [DisplayService.cpp](../../settings-daemon/src/DisplayService.cpp), [Daemon.cpp](../../settings-daemon/src/Daemon.cpp), [MonitorForm.qml](../../settings-application/ui/MonitorForm.qml))**:
  - `Output::info()`와 `DisplayDbus::GetOutput()`에 `phys_width`, `phys_height`(mm)를 추가했다.
  - `HiDpiScale`은 유효한 EDID 물리 크기(50mm 이상)로 평균 DPI를 계산하고, 135 DPI 이상에서 `dpi / 110.0`을 0.25 단위로 반올림한 권장 배율(`[1.0, 4.0]`)을 산출한다.
  - `SettingsStore`의 `"hidpi": {"auto_scale": true}`(기본 `true`)가 켜져 있고 해당 모니터에 수동 저장된 `scale`이 없으면 연결/시작 시 권장 배율을 자동 적용한다.
  - `MonitorForm.qml`에 `Automatic HiDPI scaling` 스위치, 5% 단위 편집 가능 `SpinBox`, 프리셋 버튼(`100%`~`200%`), 감지된 DPI·권장 배율 표시 및 `Use Recommended` 버튼을 추가했다.

---

## 6. SDDM 설치/등록 및 제거

- **CMake 설치 규칙 ([CMakeLists.txt](../../CMakeLists.txt))**:
  - 모든 바이너리와 [pane-session.in](../../packaging/pane-session.in)을 `${CMAKE_INSTALL_BINDIR}`에 설치한다(모든 자식 프로세스가 `/proc/self/exe` 형제 바이너리를 우선 탐색하므로 `/opt/pane-compositor/bin` 배치가 그대로 동작한다).
  - SDDM 기본 `SessionDir`인 `/usr/local/share/wayland-sessions/pane-compositor.desktop`, 포털 파일 `/usr/local/share/xdg-desktop-portal/{pane-portals.conf,portals/pane.portal}`, D-Bus 서비스 `/usr/local/share/dbus-1/services/org.freedesktop.impl.portal.desktop.pane.service`를 설치한다.
- **스크립트**:
  - [scripts/install.sh](../../scripts/install.sh): `cmake`나 컴파일러 없이 이미 빌드된 `build/pane-*` 바이너리 7개(`--build-dir` 지정 가능)와 `packaging/`·PAM 파일만 `install`/`sed`로 바로 복사·등록한다. 기본 경로는 `/opt/pane-compositor`(`/opt` 생성 불가 시 또는 `--usr-local` 지정 시 `/usr/local`), PAM은 `/etc/pam.d/pane-lockscreen`에 설치.
  - [scripts/uninstall.sh](../../scripts/uninstall.sh): `/opt/pane-compositor`, `/usr/local/bin/pane-*`, `/usr/local/share` 및 `/usr/share`의 SDDM·포털·D-Bus 등록 파일, `/etc/pam.d` 및 `/usr/lib/pam.d`의 `pane-lockscreen` PAM 파일을 모두 정리한다(`--dry-run` 지원).

---

## 검증

- 빌드: `cmake --build build -j 8` 성공
- 전체 테스트: `ctest --test-dir build --output-on-failure` — **48/48 통과**
  - 신규 단위 테스트: `pane-hidpi-scale`, `pane-portal-settings-service`
  - 보강된 테스트: `pane-shell-ui`, `pane-shell-bar-screens`, `pane-power-service`, `pane-settings-power-client`, `pane-settings-navigation`
- QML 정적 검사: `pane-shell_qmllint` 통과
- 설치 검증: `DESTDIR` 스테이징 설치 트리 확인, `bash -n scripts/install.sh scripts/uninstall.sh`, `./scripts/uninstall.sh --dry-run` 통과
