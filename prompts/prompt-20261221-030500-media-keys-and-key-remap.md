# Prompt 20261221-030500: 볼륨/밝기 키 지원 및 키보드 키 리매핑 설정

## User request (ko)

두 가지 기능을 추가한다.

1. 볼륨 업/다운 및 밝기 업/다운 키 지원 (`XF86AudioRaiseVolume`, `XF86AudioLowerVolume`, `XF86AudioMute`, `XF86MonBrightnessUp`, `XF86MonBrightnessDown`)
2. 설정 앱의 입력(`Inputs`) 키보드 상세 설정에서 특정 키를 다른 키로 바꾸는 기능 지원 (예: `Alt-R` → `한/영(Hangul)`, `Caps Lock` → `Escape`/`Ctrl` 등)

## 공식 문서 및 외부 라이브러리 검토 (`AGENTS.md`)

- **볼륨/밝기 제어**: 이미 `settings-daemon`에 `AudioService` (libpulse)와 `BrightnessService` (커널 백라이트 + `ddcutil-service`)가 구현되어 있음. 컴포지터는 이벤트 루프를 블로킹하지 않기 위해 D-Bus 시그널(`MediaKey(s action)`)만 발행하고, `settings-daemon`이 수신해 기존 `AudioService`/`BrightnessService`로 비동기 적용한다. 신규 외부 라이브러리 불필요.
- **키 리매핑 (`xkbcommon`)**: 이미 컴포지터에 링크된 `libxkbcommon`의 공식 API `xkb_keymap_new_from_string(..., XKB_KEYMAP_FORMAT_TEXT_V1, ...)`를 사용한다.
  - `xkb_symbols` 블록에 `replace key <FROM> { [ <TargetKeysym> ] };` + `modifier_map None { <FROM> };` (+ 대상이 모디파이어인 경우 해당 `modifier_map`)를 생성해 컴파일한 `xkb_keymap`을 모든 물리 키보드에 즉시 적용한다(`wlr_keyboard_set_keymap`).
  - 장점: `Alt-R` → `Hangul` 리매핑 시 `Mod1(Alt)` 모디파이어가 자동으로 제거되고, wlroots `xkb_state`·단축키·Fcitx 5(`keyboard_grab` keymap)·Wayland/XWayland 앱 전체에 일관되게 즉시 반영된다. 신규 외부 라이브러리 불필요.

## What to implement

### 기능 1: 볼륨 업/다운 및 밝기 업/다운 키 지원

1. **`compositor`**:
   - `ShortcutActions.cpp`: 5개 단축키 액션 추가 (`audio.volume_up` = `XF86AudioRaiseVolume`, `audio.volume_down` = `XF86AudioLowerVolume`, `audio.mute` = `XF86AudioMute`, `brightness.up` = `XF86MonBrightnessUp`, `brightness.down` = `XF86MonBrightnessDown`).
   - `Server` / `InputDbus` (`org.pane.Compositor.Inputs`): `MediaKey(s action)` D-Bus 시그널 추가 (`"volume_up"`, `"volume_down"`, `"volume_mute"`, `"brightness_up"`, `"brightness_down"`).
2. **`settings-daemon`**:
   - `InputClient`: `MediaKey(s)` 시그널 구독 → `mediaKeyPressed(QString)` 전달.
   - `AudioService`: `stepDefaultVolume(double delta)` (기본 출력 장치 ±5%, 0~100% 클램프, 0% 음소거/상승 시 음소거 해제), `toggleDefaultMute()` 추가.
   - `BrightnessService`: `stepBrightness(double delta)` (내장 화면 우선, 없으면 첫 제어 가능 화면 ±5%, 1%~100% 클램프, JSON 저장 및 `BrightnessChanged` 발행) 추가.
   - `Daemon`: `InputClient::mediaKeyPressed`를 `AudioService`/`BrightnessService`에 연결.

### 기능 2: 키보드 키 리매핑 (예: `Alt-R` → `Hangul`)

1. **`compositor`**:
   - `KeymapBuilder` (신규 `compositor/include/pane/KeymapBuilder.hpp`, `compositor/src/KeymapBuilder.cpp`):
     - `(fromKey, toKeysym)` 매핑 목록 검증(허용된 XKB 키코드명 `<RALT>`, `<CAPS>` 등 + `xkb_keysym_from_name` 유효성 검증) 및 `xkb_keymap_new_from_string`으로 커스텀 `xkb_keymap*` 생성.
     - 모디파이어 정리(`modifier_map None { <FROM> };` + 대상이 모디파이어일 때 해당 `modifier_map` 추가).
     - 순수 단위 테스트 `compositor/tests/KeymapBuilderTest.cpp` (`RALT→Hangul` 시 `Mod1` 미활성 + `Hangul` 출력, `CAPS→Escape`, `CAPS→Control_L` 시 `Control` 활성 등 검증).
   - `Keyboard` (`Keyboard.hpp/.cpp`): `applyKeymap(xkb_keymap*)` 추가(물리 키보드에만 적용, 가상 키보드는 자체 keymap 유지).
   - `Server` (`Server.hpp/.cpp`) & `InputMethodRelay`:
     - `keyRemaps()` / `setKeyRemaps(vector<KeyRemap>)` 추가 → 모든 물리 키보드에 새 `xkb_keymap` 즉시 적용 및 활성 `keyboard_grab`에 갱신된 keymap 동기화.
   - `InputDbus` (`org.pane.Compositor.Inputs`):
     - `GetKeyRemaps() → a{ss}`, `SetKeyRemaps(a{ss}) → b`, `KeyRemapsChanged()` 추가.
2. **`settings-daemon`**:
   - `SettingsStore`: `display-settings.json` `"inputs.key_remaps"` 객체 (`{"RALT": "Hangul", ...}`) 읽기/쓰기 추가.
   - `InputClient` / `InputService` (`org.pane.Settings.Inputs`) / `Daemon`:
     - `GetKeyRemaps() → a{sv}` (또는 `QVariantMap`), `SetKeyRemaps(a{sv}) → b`, `KeyRemapsChanged()`.
     - 데몬 시작 시 저장된 `key_remaps`를 컴포지터에 자동 적용 (`Daemon::applyStoredInputs()`).
3. **`settings-application` (`InputsDetail.qml`)**:
   - `InputSettingsClient`: `keyRemaps` (`QVariantMap`) 조회/변경 및 `KeyRemapsChanged` 구독.
   - `InputsDetail.qml`: `Key Remapping` 섹션 추가 — 현재 등록된 리매핑 목록(행별 삭제 버튼) + 원본 키(`Right Alt`, `Right Ctrl`, `Caps Lock`, `Left Alt`, `Left Ctrl`, `Left Super`, `Right Super`, `Menu`, `Escape`, `Tab`, `Insert`, `Delete` 등) / 대상 키(`Hangul (한/영)`, `Hanja (한자)`, `Escape`, `Left Ctrl`, `Right Ctrl`, `Left Alt`, `Right Alt`, `Caps Lock`, `Left Super`, `Backspace`, `Delete`, `Volume Up/Down/Mute`, `Brightness Up/Down`, `Disabled` 등) 선택 후 추가 UI.
4. **테스트 및 문서**:
   - `compositor/tests/KeymapBuilderTest.cpp`, `settings-daemon/tests/SettingsStoreTest.cpp`, `settings-application/tests/tst_navigation.qml`, `docs/Dbus.md`.

## 변경 예정 파일 (사용자 승인 후 작업)

- **신규**:
  - `compositor/include/pane/KeymapBuilder.hpp`, `compositor/src/KeymapBuilder.cpp`, `compositor/tests/KeymapBuilderTest.cpp`
- **수정**:
  - `compositor/CMakeLists.txt`, `compositor/src/ShortcutActions.cpp`
  - `compositor/include/pane/Keyboard.hpp`, `compositor/src/Keyboard.cpp`
  - `compositor/include/pane/InputMethodRelay.hpp`, `compositor/src/InputMethodRelay.cpp`
  - `compositor/include/pane/InputDbus.hpp`, `compositor/src/InputDbus.cpp`
  - `compositor/include/pane/Server.hpp`, `compositor/src/Server.cpp`
  - `settings-daemon/src/SettingsStore.cpp`, `settings-daemon/tests/SettingsStoreTest.cpp`
  - `settings-daemon/include/pane/daemon/AudioService.hpp`, `settings-daemon/src/AudioService.cpp`
  - `settings-daemon/include/pane/daemon/BrightnessService.hpp`, `settings-daemon/src/BrightnessService.cpp`
  - `settings-daemon/include/pane/daemon/InputClient.hpp`, `settings-daemon/src/InputClient.cpp`
  - `settings-daemon/include/pane/daemon/InputService.hpp`, `settings-daemon/src/InputService.cpp`
  - `settings-daemon/src/Daemon.cpp`
  - `settings-application/include/pane/settings/InputSettingsClient.hpp`, `settings-application/src/InputSettingsClient.cpp`
  - `settings-application/ui/InputsDetail.qml`, `settings-application/tests/tst_navigation.qml`
  - `docs/Dbus.md`

## 확정된 결정 및 구현 결과

- **볼륨/밝기 조절 단위**: 1회 누를 때 5% (`0.05`).
- **잠금 화면 동작**: 잠금 화면 활성 상태(`sessionLocked()`)에서도 볼륨 업/다운/음소거 및 밝기 업/다운 키가 동작함 (`Keyboard::handlePress`).
- **D-Bus 키 리매핑 시그니처**: 컴포지터(`org.pane.Compositor.Inputs`)와 데몬(`org.pane.Settings.Inputs`) 모두 `a{sv}` (`QVariantMap`)로 통일하여 Qt6 D-Bus 및 QML에서 추가 메타타입 등록 없이 동작.
- **검증 결과**:
  - `cmake --build build --parallel`: 경고/오류 없이 전체 빌드 성공.
  - `cmake --build build --target pane-settings_qmllint`: 통과.
  - `ctest --test-dir build -E pane-screenshot-path --output-on-failure`: 45/45 전체 통과 (`pane-keymap-builder`, `pane-settings-store`, `pane-settings-navigation` 포함).
