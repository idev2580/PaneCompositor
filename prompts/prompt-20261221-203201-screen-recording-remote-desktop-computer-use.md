# 화면 녹화, 원격 제어(`RemoteDesktop`/`libeis`) 및 Computer Use 기반 기능 구현 계획

- 작성일: 2026-12-21
- 목표: PaneCompositor가 Wayland 표준 화면 녹화/공유(모니터 및 개별 창), 스크린샷 포털, 원격 입력(`RemoteDesktop` + `libeis`), 창 목록/좌표/PID 조회 및 제어, 백그라운드 클립보드 제어, 권한 동의 및 상태 표시 UI, `AT-SPI2` 접근성 환경을 모두 갖춰 ChatGPT Community Computer Use 및 일반 Wayland 녹화·원격 제어 클라이언트를 사용할 수 있도록 구현한다.

## 확정된 사용자 결정 사항

1. **포털 백엔드 구성:** Pane 자체 포털 백엔드에서 `ScreenCast`, `RemoteDesktop`, `Screenshot`, `Settings`를 통합 구현한다(KDE/KWin과 동일한 구조, 단일 세션에서 `RemoteDesktop` + `ScreenCast` 결합 지원).
2. **입력 에뮬레이션 서버 라이브러리:** Freedesktop 공식 `libeis` (`libei` 프로젝트의 서버 라이브러리)를 사용하여 표준 `RemoteDesktop.ConnectToEIS`를 지원한다.
3. **PipeWire 스트리밍 라이브러리:** `libpipewire-0.3`을 직접 사용한다(DMA-BUF 및 SHM 버퍼 직접 제어).
4. **포털 실행 파일 구조:** 별도 실행 파일 `pane-portal`로 분리한다(`pane-polkit-agent`·`pane-lockscreen`과 동일한 구조).
5. **보안 정책 (Sway/wlroots 방식):** `wp_security_context_v1` (`wlr_security_context_manager_v1`)을 구현해 비샌드박스 호스트 앱에는 캡처·가상 포인터·클립보드 제어 프로토콜을 직접 허용하고(`grim`, `wf-recorder`, `wl-copy` 등 동작), `wp_security_context_v1`로 연결된 샌드박스 앱(Flatpak 등)에는 특권 프로토콜을 차단해 `xdg-desktop-portal` 경유를 강제한다.
6. **백그라운드 클립보드 제어:** `ext-data-control-v1`과 `wlr-data-control-v1` 둘 다 구현한다.
7. **창 목록·좌표·크기·PID 조회 및 제어:** `org.pane.Compositor.Windows` D-Bus 확장(목록·PID·논리 좌표/크기·활성화·이동·크기 조절·닫기)과 Wayland 표준 `ext_foreign_toplevel_list_v1`을 모두 구현한다.
8. **동의 UI 및 상태 표시:** Qt Quick 동의 대화상자(모니터·창·입력 장치 선택) + `restore_token` 영속 저장 + `TopBar` 활성 표시 및 즉시 중단 버튼을 모두 구현한다.
9. **새 빌드 의존성 처리:** `libeis-1.0`, `libpipewire-0.3`을 필수 의존성으로 추가하고 `CMakeLists.txt` 및 `Install.md`(Debian/Fedora/Arch/openSUSE)에 반영한다.
10. **`Settings` 포털 위치:** 기존 `pane-settings-daemon`의 `org.freedesktop.impl.portal.Settings`를 `pane-portal`로 이전해 `org.freedesktop.impl.portal.desktop.pane` 단일 프로세스가 `Settings`·`Screenshot`·`ScreenCast`·`RemoteDesktop`을 모두 담당한다(설정값은 `org.pane.Settings.Shell` D-Bus에서 구독).
11. **접근성(`AT-SPI2`) 세션 환경:** `packaging/pane-session.in`에 접근성 환경변수를 추가하고 `Install.md`에 `AT-SPI2` 런타임 안내를 반영한다.

---

## 사전 준비 (개발 환경)

- 현재 개발 머신(openSUSE Tumbleweed)에 `libeis-1.0` 및 `libpipewire-0.3` 개발 헤더가 미설치 상태이므로 구현 착수 전 `libei-devel`, `pipewire-devel` 설치가 필요하다.
  - Debian: `libeis-dev`, `libpipewire-0.3-dev`
  - Fedora: `libei-devel`, `pipewire-devel`
  - Arch Linux: `libei`, `pipewire`
  - openSUSE Tumbleweed: `libei-devel`, `pipewire-devel`

---

## 단계별 구현 계획

### Phase 1. 컴포지터 보안 컨텍스트 및 Wayland 프로토콜 확장 (`compositor/`)

1. **`wp_security_context_v1` 및 글로벌 필터 통합**
   - 신규 파일: `compositor/include/pane/SecurityContext.hpp`, `compositor/src/SecurityContext.cpp`
   - `wlr_security_context_manager_v1_create(display_)` 생성.
   - `Server::filterGlobal`에서 `SessionLock`, `XwaylandManager`, `SecurityContext` 세 필터를 단일 지점에서 조합(기존 `XwaylandManager::filterGlobal` 덮어쓰기 문제 함께 해소).
   - `wlr_security_context_manager_v1_lookup_client(manager, client) != nullptr`인 샌드박스 클라이언트에는 아래 특권 글로벌을 숨김:
     - `zwlr_screencopy_manager_v1`, `ext_image_copy_capture_manager_v1`, `ext_output_image_capture_source_manager_v1`, `ext_foreign_toplevel_image_capture_source_manager_v1`
     - `zwlr_virtual_pointer_manager_v1`, `zwp_virtual_keyboard_manager_v1`
     - `zwlr_foreign_toplevel_manager_v1`, `ext_foreign_toplevel_list_v1`
     - `ext_data_control_manager_v1`, `zwlr_data_control_manager_v1`
     - `wp_security_context_manager_v1` (중첩 샌드박스 생성 방지)
   - 기존 `ScreencopyAccess`의 하드코딩된 바이너리명 필터를 `SecurityContext`로 대체(컴포지터 내부 `GrimCapture`는 기존처럼 비샌드박스 연결로 정상 동작).
2. **가상 포인터 상시 제공**
   - 신규 파일: `compositor/include/pane/VirtualPointerManager.hpp`, `compositor/src/VirtualPointerManager.cpp`
   - `wlr_virtual_pointer_manager_v1_create(display_)`를 일반 세션에서도 항상 생성하고 `Server::addInputDevice`에 연결.
   - `TestInput`은 `PANE_TEST_INPUT=1` 시 상시 seat capability 유지용으로 단순화.
3. **표준 창 목록 및 개별 창(Toplevel) 캡처**
   - 신규 파일: `compositor/include/pane/ExtForeignToplevel.hpp`, `compositor/src/ExtForeignToplevel.cpp`, `compositor/include/pane/ToplevelCapture.hpp`, `compositor/src/ToplevelCapture.cpp`
   - `wlr_ext_foreign_toplevel_list_v1_create(display_, 1)` 생성 및 `View`(`XdgView`, `XwaylandView`)별 `wlr_ext_foreign_toplevel_handle_v1` 생명주기·메타데이터(`title`, `app_id`, `identifier`) 동기화.
   - `wlr_ext_foreign_toplevel_image_capture_source_manager_v1_create(display_, 1)` 생성 및 `capture_request` 처리: `View::sceneTree()->node`에 대해 `wlr_ext_image_capture_source_v1_create_with_scene_node()`를 생성·캐싱 후 `request_accept()` 호출.
4. **백그라운드 클립보드 제어 프로토콜**
   - `Server::createProtocolGlobals()`에 `wlr_ext_data_control_manager_v1_create(display_, 1)` 및 `wlr_data_control_manager_v1_create(display_)` 추가.
5. **단위 테스트**
   - `compositor/tests/SecurityContextTest.cpp`: 샌드박스/비샌드박스 글로벌 필터 정책 검증.

### Phase 2. 컴포지터 창 조회·제어 D-Bus API 확장 (`compositor/`)

1. **`View` 메타데이터 확장** (`View.hpp`, `XdgView.cpp`, `XwaylandView.cpp`)
   - 창 고유 ID(`uint64_t id()`), `clientPid()`(`wl_client_get_credentials` / `wlr_xwayland_surface->pid`), 논리 위치·크기(`logicalBounds()`), 소속 출력명(`outputName()`), `ext_foreign_toplevel_list_v1` 식별자(`toplevelIdentifier()`), 활성 상태(`active()`).
2. **`org.pane.Compositor.Windows` 확장** (`WindowsDbus.hpp/.cpp`, `Server.cpp`)
   - `ListWindows() → aa{sv}`: 스택 순서(최상단 우선)로 `id`(t), `identifier`(s), `app_id`(s), `title`(s), `pid`(i), `x`(i), `y`(i), `width`(i), `height`(i), `output`(s), `active`(b), `minimized`(b), `maximized`(b), `fullscreen`(b) 반환.
   - `ActivateWindow(t id) → b`
   - `MoveResizeWindow(t id, i x, i y, i width, i height) → b`
   - `CloseWindow(t id) → b`
   - 기존 `CenterWindow(s app_id, s title) → b` 유지.
   - 시그널 `WindowsChanged()` 추가.
3. **단위 테스트 및 문서**
   - `WindowsDbus` 직렬화/검증 테스트 및 `docs/Dbus.md` 갱신.

### Phase 3. 컴포지터 `libeis` Emulated Input Server 및 `RemoteInputDbus` (`compositor/`)

1. **`libeis` 서버 및 입력 브리지**
   - `compositor/CMakeLists.txt`에 `pkg_check_modules(LIBEIS REQUIRED IMPORTED_TARGET libeis-1.0)` 추가.
   - 신규 파일:
     - `compositor/include/pane/EisServer.hpp`, `compositor/src/EisServer.cpp`: `eis_new()`, `eis_setup_backend_fd()`, `wl_event_loop_add_fd(eis_get_fd())`, 클라이언트별 세션 생성(`eis_backend_fd_add_client`) 및 종료.
     - `compositor/include/pane/EisClient.hpp`, `compositor/src/EisClient.cpp`: 클라이언트별 허용 장치(`keyboard`/`pointer`/`touch`), Seat 및 출력 `eis_region`(논리 좌표 + scale) 관리, 눌린 키·버튼·터치 상태 추적(연결 끊김 시 자동 release).
     - `compositor/include/pane/EisInputBridge.hpp`, `compositor/src/EisInputBridge.cpp`: `EIS_EVENT_*` → `Cursor` / `Seat` 입력 이벤트 변환 및 세션 잠금(`sessionLocked()`) 시 입력 차단.
2. **내부 제어 D-Bus (`org.pane.Compositor.RemoteInput`)**
   - 신규 파일: `compositor/include/pane/RemoteInputDbus.hpp`, `compositor/src/RemoteInputDbus.cpp`
   - 메서드:
     - `OpenEisSession(u devices) → (sh)` (세션 ID + EIS 클라이언트 FD 반환)
     - `CloseEisSession(s session_id) → b`
     - 구형 `RemoteDesktop` D-Bus 직접 입력 호환 메서드(`NotifyPointerMotion`, `NotifyPointerMotionAbsolute`, `NotifyPointerButton`, `NotifyPointerAxis`, `NotifyPointerAxisDiscrete`, `NotifyKeyboardKeycode`, `NotifyKeyboardKeysym`, `NotifyTouchDown/Motion/Up`)
   - 시그널: `SessionClosed(s session_id)`
3. **단위 테스트**
   - `compositor/tests/EisInputBridgeTest.cpp`: 장치 비트마스크 매핑, 절대 좌표→출력 레이아웃 변환, 연결 종료 시 눌린 키/버튼 해제 검증.

### Phase 4. `pane-portal` 통합 `xdg-desktop-portal` 백엔드 신설 (`portal/`)

새 서브프로젝트 `portal/` 추가 (`CMakeLists.txt`에 `PANE_BUILD_PORTAL` 옵션 추가, `Qt6::Quick`, `Qt6::QuickControls2`, `Qt6::DBus`, `LayerShellQt::Interface`, `wayland-client`, `wayland-protocols`, `libpipewire-0.3` 사용).

1. **컴포지터 자동 관리**
   - `compositor/include/pane/PortalProcess.hpp`, `compositor/src/PortalProcess.cpp` (`PolkitAgentProcess` 패턴) 추가 및 `Server`에서 자동 실행·정리.
2. **공통 포털 인프라**
   - `portal/src/main.cpp`, `portal/src/PortalApplication.hpp/.cpp`: `org.freedesktop.impl.portal.desktop.pane` 소유, `/org/freedesktop/portal/desktop` 등록.
   - `portal/src/PortalRequest.hpp/.cpp`: `org.freedesktop.impl.portal.Request` (`Close`).
   - `portal/src/PortalSession.hpp/.cpp`: `org.freedesktop.impl.portal.Session` (`Close`, `Closed` 시그널), `ScreenCast` 단독 및 `RemoteDesktop`+`ScreenCast` 결합 세션 상태 공유.
   - `portal/src/RestoreTokenStore.hpp/.cpp`: `~/.config/pane/portal-restore-tokens.json` (`0600`)에 `persist_mode`(1/2), `app_id`, 장치/소스 정보 저장·조회·폐기.
   - `portal/src/ColorSchemeClient.hpp/.cpp`: `org.pane.Settings.Shell` 구독(동의 UI 테마 및 `SettingsPortal` 공용).
3. **`org.freedesktop.impl.portal.Settings` 이전**
   - `portal/src/SettingsPortal.hpp/.cpp`: 기존 `settings-daemon/src/PortalSettingsService.cpp` 기능 이전(`ReadAll`, `Read`, `SettingChanged`, `color-scheme`, `accent-color`).
   - `settings-daemon`에서 `PortalSettingsService` 및 `org.freedesktop.impl.portal.desktop.pane` 등록 제거.
4. **`org.freedesktop.impl.portal.Screenshot`**
   - `portal/src/ScreenshotPortal.hpp/.cpp`: `Screenshot`(비대화형 전체 화면 및 대화형 전체/창/영역 선택) 및 `PickColor` 구현.
5. **Wayland 캡처 + PipeWire 스트리밍 엔진 (`libpipewire-0.3`)**
   - `portal/src/WaylandCaptureClient.hpp/.cpp`: `wayland-scanner`로 생성한 `ext-image-copy-capture-v1`, `ext-image-capture-source-v1`, `ext-foreign-toplevel-list-v1` 클라이언트 바인딩(모니터·개별 창 캡처, DMA-BUF/SHM 버퍼 관리, 커서 포함/숨김 옵션 지원).
   - `portal/src/PipeWireContext.hpp/.cpp`, `portal/src/PipeWireStream.hpp/.cpp`: PipeWire 코어/스트림 노드 생성, 프레임 푸시, 리사이즈/포맷 재협상, `OpenPipeWireRemote` FD 발급.
6. **`org.freedesktop.impl.portal.ScreenCast` & `org.freedesktop.impl.portal.RemoteDesktop`**
   - `portal/src/ScreenCastPortal.hpp/.cpp`: `CreateSession`, `SelectSources`, `Start`, `OpenPipeWireRemote`, `AvailableSourceTypes` (`1|2`), `AvailableCursorModes` (`1|2`).
   - `portal/src/RemoteDesktopPortal.hpp/.cpp`: `CreateSession`, `SelectDevices`(`types`, `persist_mode`, `restore_token`), `Start`, `ConnectToEIS`, 구형 `Notify*` 중계, `AvailableDeviceTypes` (`1|2|4`).
   - 결합 세션(`RemoteDesktop.CreateSession` → `ScreenCast.SelectSources` → `RemoteDesktop.Start`)에서 단일 동의 UI로 일괄 승인 및 `streams` + `devices` + `restore_token` 반환.
7. **Qt Quick 동의 대화상자 및 상태 D-Bus**
   - `portal/src/ConsentDialogController.hpp/.cpp`, `portal/ui/ConsentDialog.qml`, `portal/ui/ScreenshotDialog.qml`, `portal/ui/Theme.qml` (LayerShellQt 오버레이).
   - `portal/src/PortalSessionsDbus.hpp/.cpp`: `org.pane.Portal.Sessions` (`ListActiveSessions`, `StopSession`, `StopAllSessions`, `ListRestoreTokens`, `RevokeRestoreToken`, `ActiveSessionsChanged`).
8. **단위 테스트 (`portal/tests/`)**
   - `RestoreTokenStoreTest`, `PortalSessionTest`, `SettingsPortalTest`, `ConsentDialog` QuickTest(`offscreen`), `pane-portal_qmllint`.

### Phase 5. `pane-shell` 상단바 활성 표시 및 즉시 중단 UI (`shell/`)

1. **`PortalStatusControl`** (`shell/include/pane/shell/PortalStatusControl.hpp`, `shell/src/PortalStatusControl.cpp`)
   - `org.pane.Portal.Sessions` 구독, 활성 화면 공유/원격 제어 상태 및 세션 목록 노출, `stopSession(id)` / `stopAll()` 호출.
2. **UI 추가** (`shell/ui/TopBar.qml`, `shell/ui/PortalStatusPopup.qml`)
   - 화면 공유·원격 제어 활성 시 `TopBar`에 상태 배지 표시.
   - 클릭 시 활성 세션 목록과 즉시 중단 버튼 표시.
3. **단위 테스트**
   - `shell/tests/`에 상태 바인딩·팝업 동작 테스트 추가 및 `pane-shell_qmllint` 검증.

### Phase 6. 패키징, `AT-SPI2` 세션 환경, 설치 스크립트 및 문서

1. **포털 등록 파일 갱신 (`packaging/`)**
   - `packaging/xdg-desktop-portal/portals/pane.portal`: `Settings;Screenshot;ScreenCast;RemoteDesktop;`
   - `packaging/xdg-desktop-portal/pane-portals.conf`: `default=pane;kde;gtk`
   - `packaging/dbus-1/services/org.freedesktop.impl.portal.desktop.pane.service.in`: `Exec=@PANE_PORTAL_EXEC@`
2. **세션 접근성(`AT-SPI2`) 설정**
   - `packaging/pane-session.in`: `QT_ACCESSIBILITY=1`, `ACCESSIBILITY_ENABLED=1` 등 기본값 export.
3. **CMake 및 설치/제거 스크립트**
   - `CMakeLists.txt`: `PANE_BUILD_PORTAL`, `PANE_PORTAL_EXEC` 추가.
   - `scripts/install.sh`, `scripts/uninstall.sh`: `pane-portal` 설치/제거 추가, `xdg-desktop-portal-wlr` 안내 문구를 `xdg-desktop-portal`·`pipewire`·`wireplumber` 기준으로 갱신.
4. **문서 갱신**
   - `Install.md`: 4개 배포판(Debian/Fedora/Arch/openSUSE)에 `libeis-1.0`, `libpipewire-0.3` 빌드 의존성 및 `pipewire`, `wireplumber`, `at-spi2-core` 런타임 의존성 반영.
   - `Readme.md`, `docs/Dbus.md`: `pane-portal`, `org.pane.Compositor.Windows` 확장, `org.pane.Compositor.RemoteInput`, `org.pane.Portal.Sessions`, `org.freedesktop.impl.portal.*` 문서화.

---

## 검증 계획

1. 전체 빌드: `cmake -S . -B build -G Ninja` 및 `cmake --build build --parallel`
2. 전체 단위 테스트 및 QML 정적 검사: `ctest --test-dir build --output-on-failure` 및 `*_qmllint`
3. 기능 통합 검증:
   - `wp_security_context_v1` 샌드박스/비샌드박스 글로벌 필터 동작 검증
   - `grim`, `wl-copy`/`wl-paste`, `ext-foreign-toplevel-list-v1` 비샌드박스 동작 검증
   - `org.pane.Compositor.Windows` 창 조회·포커스·이동·크기 조절·닫기 검증
   - `org.freedesktop.portal.Screenshot`, `ScreenCast`(모니터/창 PipeWire 스트림), `RemoteDesktop`(`ConnectToEIS` + `libei` 입력 주입 + `restore_token` 재연결) 검증
   - `TopBar` 활성 배지 표시 및 즉시 중단 동작 검증
