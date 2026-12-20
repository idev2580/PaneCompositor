# Prompt 20261221-013800: 바탕화면, 창 닫힘 포커스 수정, 설정 앱 분류, Wayland 입력기 연결 (`qt` 브랜치)

## User request (ko)

Pane compositor(`qt` 브랜치)의 버그를 수정하고 기능을 확장한다. 아래 4가지를 순차적으로 하나씩 진행한다.

1. 바탕화면 기능 구현 (설정 가능해야 함)
2. 현재 창 닫으면 자꾸 첫 번째 앱에 포커스 자동으로 이동하는 현상 제거
3. 설정 앱 분류 추가 (입출력 / 네트워크 / 셸 동작(단축키 등) / 전원으로 구분, 버튼을 타고 들어가는 것이 아니라 각 메뉴 항목들을 텍스트 헤더로 묶어 표시)
4. KDE의 Wayland 환경 입력기 세팅과 동일하게 입력기 연결 (Virtual Keyboard를 통한 연결)

## 전체 진행 순서 (순차 진행)

각 단계마다 설계·외부 라이브러리 검토·세부 결정 및 파일 변경 승인을 받은 뒤 구현·검증하고 다음 단계로 진행한다.

- **1단계**: 바탕화면 기능 구현 (설정 가능) — *완료*
- **2단계**: 창 닫힘 시 첫 번째 앱으로 포커스 자동 이동 현상 제거 — *완료*
- **3단계**: 설정 앱 사이드바 분류 추가 (입출력 / 네트워크 / 셸 동작 / 전원) — *완료*
- **4단계**: KDE Wayland 방식 입력기 연결 (`zwp_virtual_keyboard_v1`, `zwp_text_input_v3`, `zwp_input_method_v2`) — *완료*

---

## 1단계 결과: 바탕화면 기능 구현 (완료)

- `settings-daemon`: `SettingsStore` JSON `"shell"` 섹션에 `wallpaper_type`, `wallpaper_path`, `wallpaper_color`, `wallpaper_fit` 추가, `ShellService` (`org.pane.Settings.Shell`) D-Bus 메서드 및 `WallpaperChanged` 시그널 구현.
- `shell`: `LayerSurface::Role::Background` (`LayerBackground`, `exclusiveZone = -1`, 4변 앵커, `KeyboardInteractivityNone`), `DesktopScreens` (전체 연결 화면 추적), `DesktopBackground.qml`, `ShellSettings` 연동.
- `settings-application`: `ShellSettingsClient` 연동 및 `ShellDetail.qml`에 Wallpaper 섹션(미리보기, 유형, `FileDialog`, 표시 방식, `ColorDialog`) 추가.
- `docs/Dbus.md` 갱신.
- 검증: 전체 빌드 성공(에러 0), `pane-shell_qmllint`·`pane-settings_qmllint` 신규 경고 0, CTest 41/42 통과(유일한 실패 `pane-screenshot-path`는 샌드박스 내 `mkdtemp failed`로 본 변경과 무관).

---

## 2단계 결과: 창 닫힘 시 첫 번째 앱 포커스 자동 이동 제거 (완료)

- `Server::clearFocus()` 추가: 잠금화면이나 exclusive 키보드 레이어 표면이 없을 때 현재 포커스된 창의 active 상태를 끄고 `wlr_seat_keyboard_notify_clear_focus`로 포커스만 해제.
- `XdgView::handleUnmap`, `XdgView::setMinimized(true)`, `XwaylandView::onUnmap`, `XwaylandView::setMinimized(true)`, `LayerSurface::handleUnmap`, `XwaylandUnmanaged::onUnmap`(부모 창 없을 때), `Server::restoreFocusAfterUnlock`(이전 표면 없을 때)에서 `focusNext` 대신 `clearFocus` 호출로 변경.
- `Server::focusNext` (창 전환 단축키 `window.focus_next`, 기본 `Alt+F1`)에서 최소화된 창(`view->minimized()`) 제외.
- 검증: `pane-compositor` 경고/에러 0, CTest 41/41 통과.

---

## 3단계 결과: 설정 앱 분류 추가 (완료)

- `settings-application/ui/SettingsSidebar.qml`: `ListModel` + `ListView.section` + KDE Kirigami 6 공식 `Kirigami.ListSectionHeader` (`text:` 속성 사용)로 10개 항목을 4개 텍스트 헤더로 묶음:
  - **Input & Output**: Display Settings, Inputs, Sound, Brightness
  - **Network**: Network, Bluetooth
  - **Shell Behavior**: Shell, Shortcuts, Lock Screen
  - **Power**: Power
- `settings-application/tests/tst_navigation.qml`: 4개 섹션 헤더와 항목 순서 검증 테스트(`test_sidebarGroupsEntriesUnderSectionHeaders`) 추가.
- 검증: `pane-settings` 빌드 성공, `SettingsSidebar.qml` `qmllint` 경고 0, `pane-settings*` 6/6 테스트 통과.

---

## 4단계 계획: KDE Wayland 방식 입력기 연결 (Virtual Keyboard 기반)

### 공식 문서 확인 요약 (KDE Plasma Wayland / Wayland Protocols / wlroots 0.20)

1. **KDE Plasma Wayland (KWin)의 Virtual Keyboard 방식**:
   - XDG 애플리케이션 디렉터리(`/usr/share/applications` 등)의 `.desktop` 파일 중 `X-KDE-Wayland-VirtualKeyboard=true`가 선언된 항목을 탐색해 설정 목록에 표시 (이 시스템에 `org.fcitx.Fcitx5.desktop`, `fcitx5-wayland-launcher.desktop`, `org.freedesktop.IBus.Panel.Wayland.Gtk3.desktop` 확인됨).
   - 사용자가 Virtual Keyboard를 선택하면(또는 세션 시작 시 저장된 설정으로) 컴포지터가 해당 `.desktop`의 `Exec=` 프로세스를 직접 실행/전환/중지하여 Wayland 입력기 프로토콜로 연결함.
2. **Wayland 프로토콜 스택 (wlroots 0.20 내장)**:
   - `zwp_text_input_v3` (`wlr_text_input_manager_v3`): 앱 ↔ 컴포지터 (텍스트 필드 포커스, 주변 텍스트, 커서 위치 사각형, preedit/commit/delete).
   - `zwp_input_method_v2` (`wlr_input_method_manager_v2`): 컴포지터 ↔ 입력기 (Fcitx 5 / IBus 등 — 활성화, 키보드 그랩, 후보창 팝업 표면, preedit/commit).
   - `zwp_virtual_keyboard_v1` (`wlr_virtual_keyboard_manager_v1`): 입력기/가상 키보드 ↔ 컴포지터 (입력기가 앱으로 raw 키 이벤트 재전송 시 사용; 물리 키보드와 구분해 입력기 `keyboard_grab`을 우회함으로써 무한 루프 방지).

### 외부 라이브러리 검토 (`AGENTS.md`)

1. **컴포지터 프로토콜**: `wlroots-0.20`에 `wlr_text_input_v3`, `wlr_input_method_v2`, `wlr_virtual_keyboard_v1`이 모두 내장되어 있어 신규 라이브러리 불필요. (`wlr_input_method_v2.h`의 C++ 예약어 `delete` 필드만 기존 `WLROOTS_CXX_COMPAT_DIR`에서 `delete_`로 치환).
2. **`.desktop` 파일 파싱 (`settings-daemon` / `compositor`)**:
   - 옵션 A: 기존 `Qt6::Core` + 표준 C++만으로 `X-KDE-Wayland-VirtualKeyboard`, `Name`, `Exec` 파싱 (추가 의존성 0개).
   - 옵션 B: 이미 시스템에 설치된 `glib-2.0` (`GKeyFile`)를 `settings-daemon`에 링크해 `.desktop` 파싱.

### 구현 내용 (What to implement)

1. **`compositor` (Wayland 입력기 프로토콜 + 입력기 프로세스 관리)**
   - `compositor/CMakeLists.txt`: `wlr/types/wlr_input_method_v2.h` C++ 호환 패치 추가 (`delete` → `delete_`).
   - `compositor/include/pane/Wlroots.hpp`: `wlr_input_method_v2.h`, `wlr_text_input_v3.h`, `wlr_virtual_keyboard_v1.h` 추가.
   - `InputMethodRelay` (`InputMethodRelay.hpp/.cpp`):
     - `wlr_text_input_manager_v3`와 `wlr_input_method_manager_v2` 생성·관리.
     - `seat_->keyboard_state.events.focus_change` 구독 → 포커스 변경 시 `text_input_v3` enter/leave 및 `input_method_v2` activate/deactivate 중계.
     - `text_input_v3` ↔ `input_method_v2` 상태 중계(surrounding text, content type, text change cause, preedit, commit, delete surrounding text).
     - `grab_keyboard` 처리: 물리 키보드 키/모디파이어를 활성 grab으로 전달 (단축키·VT 전환·전원 키 우선, 가상 키보드 이벤트는 grab 우회).
     - `new_popup_surface` (`InputMethodPopup`): `overlayLayer_`에 후보창 팝업 배치, 포커스 표면 원점 + `cursor_rectangle` 기준 출력 경계 클램핑 및 `send_text_input_rectangle`.
   - `Keyboard` (`Keyboard.hpp/.cpp`) + `Server`:
     - `wlr_virtual_keyboard_manager_v1` 생성 및 `new_virtual_keyboard` 처리.
     - 가상 키보드는 자체 keymap을 유지하고 `isVirtual = true`로 표시해 IME `keyboard_grab`을 우회.
   - `InputMethodProcess` (`InputMethodProcess.hpp/.cpp`) + `DesktopExec` (`DesktopExec.hpp/.cpp`, 순수 파서):
     - 선택된 `.desktop` 파일의 `Exec=`를 Desktop Entry 규격(따옴표·필드 코드 제거)으로 파싱해 컴포지터 자식으로 실행/교체/종료.
   - `InputDbus` (`org.pane.Compositor.Inputs`):
     - `GetVirtualKeyboard() → s`, `SetVirtualKeyboard(s) → b`, `VirtualKeyboardChanged()` 추가.
2. **`settings-daemon` (Virtual Keyboard 카탈로그 + JSON 저장 + D-Bus)**
   - `VirtualKeyboardCatalog` (`VirtualKeyboardCatalog.hpp/.cpp`): XDG `applications` 디렉터리에서 `X-KDE-Wayland-VirtualKeyboard=true` `.desktop` 파일 탐색 (`id`, `name`).
   - `SettingsStore`: `display-settings.json`의 `"inputs"` 섹션에 `virtual_keyboard` 저장.
   - `InputClient` / `InputService` (`org.pane.Settings.Inputs`) / `Daemon`:
     - `GetVirtualKeyboard() → s`, `SetVirtualKeyboard(s) → b`, `ListVirtualKeyboards() → aa{sv}`, `VirtualKeyboardChanged()`.
     - 데몬 시작 시 저장된 `virtual_keyboard`를 컴포지터에 자동 적용.
3. **`settings-application` (Inputs 페이지 Virtual Keyboard 선택 UI)**
   - `InputSettingsClient`: `virtualKeyboard`, `virtualKeyboards`, `setVirtualKeyboard(id)` 연동.
   - `InputsDetail.qml`: `Virtual Keyboard` 섹션 및 `ComboBox` (`None` + 감지된 입력기 목록) 추가.
4. **문서 및 테스트**
   - `docs/Dbus.md`

### 4단계 결과 (완료)

- `glib-2.0` (`GKeyFile`, `g_shell_parse_argv`)를 `compositor`와 `settings-daemon`에 링크해 KDE KWin과 동일한 `X-KDE-Wayland-VirtualKeyboard=true` `.desktop` 탐색·실행 구현 완료.
- `compositor`: `InputMethodRelay` (`zwp_text_input_v3` + `zwp_input_method_v2` + `zwp_virtual_keyboard_v1`), `InputMethodPopup`, `InputMethodProcess`, `DesktopExec`, `Keyboard` 물리/가상 키보드 구분 및 그랩 우회, `InputDbus` Virtual Keyboard API 추가.
- `settings-daemon`: `VirtualKeyboardCatalog`, `SettingsStore` JSON `"inputs.virtual_keyboard"`, `InputClient`, `InputService`, `Daemon` 시작 시 자동 적용 추가.
- `settings-application`: `InputSettingsClient` 및 `InputsDetail.qml` Virtual Keyboard 섹션 추가, `docs/Dbus.md` 갱신.
- 검증: 전체 빌드 경고/에러 0, CTest 43/43 통과 (`pane-desktop-exec`, `pane-virtual-keyboard-catalog`, `pane-settings-navigation` 포함). 갱신.
   - 단위 테스트: `DesktopExec` 파서 테스트, `VirtualKeyboardCatalog` 테스트, `SettingsStoreTest` 확장.

### 변경 예정 파일 (4단계 — 사용자 승인 후 작업)

- 신규:
  - `compositor/include/pane/InputMethodRelay.hpp`, `compositor/src/InputMethodRelay.cpp`
  - `compositor/include/pane/InputMethodPopup.hpp`, `compositor/src/InputMethodPopup.cpp`
  - `compositor/include/pane/InputMethodProcess.hpp`, `compositor/src/InputMethodProcess.cpp`
  - `compositor/include/pane/DesktopExec.hpp`, `compositor/src/DesktopExec.cpp`
  - `compositor/tests/DesktopExecTest.cpp`
  - `settings-daemon/include/pane/daemon/VirtualKeyboardCatalog.hpp`, `settings-daemon/src/VirtualKeyboardCatalog.cpp`
  - `settings-daemon/tests/VirtualKeyboardCatalogTest.cpp`
- 수정:
  - `compositor/CMakeLists.txt`, `compositor/include/pane/Wlroots.hpp`
  - `compositor/include/pane/Server.hpp`, `compositor/src/Server.cpp`
  - `compositor/include/pane/Keyboard.hpp`, `compositor/src/Keyboard.cpp`
  - `compositor/include/pane/InputDbus.hpp`, `compositor/src/InputDbus.cpp`
  - `settings-daemon/CMakeLists.txt`, `settings-daemon/src/SettingsStore.cpp`
  - `settings-daemon/include/pane/daemon/InputClient.hpp`, `settings-daemon/src/InputClient.cpp`
  - `settings-daemon/include/pane/daemon/InputService.hpp`, `settings-daemon/src/InputService.cpp`
  - `settings-daemon/src/Daemon.cpp`, `settings-daemon/tests/SettingsStoreTest.cpp`
  - `settings-application/include/pane/settings/InputSettingsClient.hpp`, `settings-application/src/InputSettingsClient.cpp`
  - `settings-application/ui/InputsDetail.qml`, `settings-application/tests/tst_navigation.qml`
  - `docs/Dbus.md`

### 4단계 결과 (완료)

- `glib-2.0` (`GKeyFile`, `g_shell_parse_argv`)를 `compositor`와 `settings-daemon`에 링크해 KDE KWin과 동일한 `X-KDE-Wayland-VirtualKeyboard=true` `.desktop` 탐색·실행 구현 완료.
- `compositor`: `InputMethodRelay` (`zwp_text_input_v3` + `zwp_input_method_v2` + `zwp_virtual_keyboard_v1`), `InputMethodPopup`, `InputMethodProcess`, `DesktopExec`, `Keyboard` 물리/가상 키보드 구분 및 그랩 우회, `InputDbus` Virtual Keyboard API 추가.
- `settings-daemon`: `VirtualKeyboardCatalog`, `SettingsStore` JSON `"inputs.virtual_keyboard"`, `InputClient`, `InputService`, `Daemon` 시작 시 자동 적용 추가.
- `settings-application`: `InputSettingsClient` 및 `InputsDetail.qml` Virtual Keyboard 섹션 추가, `docs/Dbus.md` 갱신.
- 검증: 전체 빌드 경고/에러 0, CTest 43/43 통과 (`pane-desktop-exec`, `pane-virtual-keyboard-catalog`, `pane-settings-navigation` 포함).
