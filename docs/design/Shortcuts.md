# 설계 문서: 단축키 커스텀 (요구사항 16번, 묶음 J)

- 관련 요청: `prompts/dev-prompt-54.md` 16번 "모든 단축키는 커스컴 가능해야 함. 설정앱."
- 분류와 답: `docs/design/RequirementsPlan.md` 7절 답 5 "기존 단축키까지만 일단 구현"
- 브랜치: `qt-j-shortcuts` 브랜치 (qt 브랜치에서 갈라짐, qt 브랜치에는 아직 합치지 않음)
- 상태: 사용자 확인 완료 (2026-12-20 05:46 KST, 질문 4개 답). 구현은 `qt-j-shortcuts` 브랜치.

## 범위

- 이번에 하는 것: 지금 컴포지터에 고정 코드로 박혀 있는 단축키를, 설정앱에서 키를 바꿀 수 있게 만드는 구조와 화면.
- 이번에 안 하는 것: 사용자가 새 동작을 만드는 단축키(예: 아무 명령 실행). 답 5에 따라 기존 단축키까지만.
- 이 구조 위에 나중에 올라갈 것: 4-2(Ctrl+Win+←/→/↑, `qt-b-window` 브랜치), 15번 Win+L(`qt-i-lockscreen` 브랜치), 18번 Print Screen(`qt-f-screenshot` 브랜치). 각 스레드는 아래 "동작 추가 방법" 대로 동작 하나를 등록만 하면 설정앱에 자동으로 나타난다.

## 지금 있는 단축키 (qt 브랜치 7cd28de 기준, 전부 확인함)

`compositor/src/Keyboard.cpp`의 `Keyboard::handleShortcut`에 고정 코드로 있다.

| 키 | 동작 | 코드 |
|---|---|---|
| Win (Super_L/Super_R) 누르는 순간 | 런처 열기/닫기 | `Server::toggleLauncher` |
| Ctrl+Alt+F1 ~ F12 | 가상 콘솔(VT) 1~12로 전환 | `Server::changeVt` (키맵이 `XF86Switch_VT_N` 키심으로 바꿔 줌) |
| Alt+Esc | 컴포지터 종료 | `Server::terminate` |
| Alt+F1 | 다음 창으로 포커스 | `Server::focusNext` |

컴포지터 밖에 있는 키 처리 (전역 단축키가 아니라 창 안에서만 동작):

| 위치 | 키 | 동작 |
|---|---|---|
| `shell/ui/PanelWindow.qml` | Esc | 열린 패널 닫기 |
| `polkit-agent/ui/AuthenticationDialog.qml` | Esc (`StandardKey.Cancel`) | 인증 창 취소 |

## 구조

기존 설정들(Inputs의 탭 클릭 등)과 같은 흐름을 따른다. 설정앱은 데몬에만 말하고, 데몬이 저장한 뒤 컴포지터에 적용한다 (`docs/Dbus.md` 데이터 흐름).

```
설정앱 "Shortcuts" 페이지
  └─(세션 버스)─▶ 데몬 org.pane.Settings.Shortcuts   ── 저장: ~/.config/pane/display-settings.json 의 "shortcuts"
                    └─(세션 버스)─▶ 컴포지터 org.pane.Compositor.Shortcuts ── 실제 키 매칭과 동작 실행
```

### 컴포지터

- `ShortcutAction` 목록: 동작 하나 = 동작 ID, 표시 이름, 기본 키 목록, 실행 함수. 기본값의 단일 출처는 컴포지터다.
- 잠금 (15번과 맞춤): 단축키를 실행하는 곳은 `ShortcutTable`의 실행 함수 한 곳뿐이다. 화면이 잠겨 있으면 그 자리에서 아무 동작도 실행하지 않는다. VT 전환은 이 표 밖의 고정 코드라서(D2) 잠긴 동안에도 동작한다. 잠긴 동안에는 키 캡처도 시작하지 않는다. 잠금 여부 확인 함수(`Server::isLocked`)는 `qt-i-lockscreen` 브랜치가 만든다.
- `ShortcutTable`: 동작 ID → 현재 키 목록. 키 하나는 두 군데 이상에 묶일 수 없다.
- `Keyboard::handleShortcut`의 고정 코드를 없애고, 눌린 키를 `ShortcutTable`에서 찾아 동작을 실행한다.
- 키 비교 방법: 수정자(Ctrl, Alt, Shift, Win)를 뺀 키맵의 기본 키심(레벨 0)과 수정자 조합이 정확히 같을 때만 일치. Caps Lock, Num Lock은 무시. 이렇게 하면 Ctrl+Alt+F1이 키맵 번역(`XF86Switch_VT_1`)과 상관없이 "Ctrl+Alt+F1"로 잡힌다. 실제 구현 전에 xkbcommon 문서로 함수 동작을 확인한다.
- 단축키로 쓰인 키는 지금처럼 앱에 전달하지 않는다 (누름과 뗌 둘 다).
- 키 입력 받기(캡처): 설정앱에서 새 키를 입력받을 때, 앱 쪽에서 키를 읽으면 컴포지터가 이미 단축키로 가로채 버려서 Alt+F1 같은 키를 입력할 수 없다. 그래서 캡처를 컴포지터가 한다. 캡처 중에는 모든 단축키가 멈추고, 다음 키 조합 하나를 받아 신호로 알려준 뒤 캡처가 끝난다. 캡처를 요청한 프로그램이 버스에서 사라지면 캡처도 자동으로 풀린다 (단축키가 영영 멈춰 있지 않게).

### 키 문자열 형식 (저장·D-Bus 공통)

- `수정자+...+키`. 수정자 순서는 `Ctrl`, `Alt`, `Shift`, `Super` 고정. 키는 xkbcommon 키심 이름 (`F1`, `Escape`, `Left`, `l`, `Print`).
- Win 키 하나만 쓰는 단축키는 `Super`.
- 설정앱 화면에는 사람이 읽는 이름으로 보여 준다: `Super`→`Win`, `Escape`→`Esc`, 글자는 대문자 (`Win+L`).

### 저장

- 데몬 `SettingsStore`에 `"shortcuts"` 구역을 추가한다: `{"동작 ID": ["키", ...]}`.
- 사용자가 바꾼 동작만 저장한다. 없는 동작은 기본값. 빈 목록 `[]`은 "단축키 없음".
- 데몬은 시작해서 컴포지터를 찾으면 저장된 값을 컴포지터에 적용한다 (탭 클릭과 같은 자리, `Daemon::start`).

### D-Bus

컴포지터 `org.pane.Compositor.Shortcuts` (`/org/pane/Compositor/Shortcuts`, `DisplayDbus` 연결 공유):

| 메서드/시그널 | 설명 |
|---|---|
| `ListActions() → aa{sv}` | 동작마다 `id`(s), `label`(s), `default_keys`(as), `keys`(as) |
| `SetOverrides(a{sas} overrides) → b` | 기본값과 다른 동작 전체를 한 번에 교체 (없는 동작은 기본값). 하나라도 형식 오류, 고정 키(Ctrl+Alt+F1~F12), 두 동작의 바꾼 키끼리 겹침이 있으면 아무것도 바꾸지 않고 D-Bus 오류(이유 포함)로 거부. 바꾼 키가 다른 동작의 기본 키와 같으면 바꾼 쪽이 갖고, 다른 동작에서는 그 기본 키가 빠진다. 모르는 동작 ID는 건너뜀 |
| `StartCapture() → b` / `CancelCapture()` | 키 캡처 시작/취소. 잠긴 동안이나 이미 캡처 중이면 시작 거부 |
| `Captured(s key)` | 캡처된 키 조합. 취소되면 빈 문자열 |
| `ShortcutsChanged()` | 키 목록이 바뀜 |

한 번에 교체하는 이유: 사용자가 Alt+F1을 "다음 창"에서 다른 동작으로 옮겼다면 저장값은 `{"window.focus_next": [], "다른 동작": ["Alt+F1"]}`이다. 하나씩 적용하면 순서에 따라 겹침으로 거부될 수 있다.

데몬 `org.pane.Settings.Shortcuts` (`/org/pane/Settings/Shortcuts`):

| 메서드/시그널 | 설명 |
|---|---|
| `GetShortcuts() → aa{sv}` | 동작마다 `id`, `label`, `default_keys`, `keys` |
| `SetShortcuts(a{sv} changes) → b` | `{동작 ID: 키 목록}` 여러 개를 한 번에 바꿈 (키 옮기기는 두 동작을 한 번에). 컴포지터가 받아들이면 저장 |
| `ResetShortcut(s id) → b` | 저장값을 지우고 기본값으로 |
| `StartCapture() → b` / `CancelCapture()` / `Captured(s)` | 컴포지터에 그대로 전달. 캡처를 시작한 프로그램이 버스에서 사라지면 데몬이 캡처를 취소 |

데몬은 저장값 중 컴포지터에 없는 동작 ID는 적용·저장에서 뺀다. 시작할 때 컴포지터가 저장값 전체를 거부하면(손으로 고친 파일 등) 동작 하나씩 적용해 받아들여진 것만 남기고 저장한다.
| `ShortcutsChanged()` | 변경 알림 |

### 설정앱

- 사이드바에 "Shortcuts" 항목 추가.
- 동작별 한 줄: 표시 이름, 현재 키(칩 모양), 버튼. 버튼은 모두 아이콘 버튼이다 (아이콘 없는 버튼은 없는 버튼 취급 규칙).
  - 키 추가: `list-add` 아이콘 → 캡처 시작
  - 키 지우기: 키 칩의 닫기 버튼 (Kirigami.Chip 기본 아이콘 `edit-delete-remove`). 칩 자체는 누를 수 없다.
  - 기본값으로: `edit-undo` 아이콘 (기본값과 다를 때만 활성)
- 캡처 중에는 "키를 누르세요" 표시와 취소 버튼(`dialog-cancel` 아이콘).
- 겹침: 입력한 키가 다른 동작에 이미 쓰이면 "이 키는 ○○에 쓰이고 있습니다" 를 보여 주고, 옮기기(`dialog-ok-apply` 아이콘) 또는 취소(`dialog-cancel` 아이콘)를 고르게 한다. 옮기면 원래 동작에서 그 키를 빼고 새 동작에 넣는다.
- 기본값으로 되돌릴 때 기본 키를 다른 동작이 쓰고 있으면 같은 확인 창으로 그 키를 되가져올지 묻는다.
- 이미 그 동작에 있는 키, 가상 콘솔 전환 키(Ctrl+Alt+F1~F12), 거부된 변경은 페이지 위쪽 알림(닫기 버튼 있음)으로 알려 준다.
- 페이지를 떠나면 진행 중인 캡처를 취소한다.
- Win을 누른 채 마우스를 누르거나 스크롤하거나 화면을 터치하면, Win을 뗄 때 런처가 열리지 않는다 (KDE와 같은 동작).

### 동작 추가 방법 (다른 스레드용)

`compositor/src/ShortcutActions.cpp`의 `shortcutActions()` 목록에 `{ID, 표시 이름, {기본 키...}, 실행 함수}` 한 줄을 추가한다. 데몬과 설정앱은 고칠 필요가 없다. 예:

```cpp
{"session.lock", "Lock the screen", {"Super+l"},
	[](Server& server) { server.lockSession(); }},
```

화면 잠금 중 단축키 막기는 `compositor/src/Shortcuts.cpp`의 `Shortcuts::run()` 첫 줄(주석 자리)에, 잠금 중 캡처 막기는 `Shortcuts::startCapture()` 첫 줄(주석 자리)에 넣는다.

예정된 ID (이번에 구현하지 않음, 이름만 미리 맞춰 둠):

| ID | 기본 키 | 담당 |
|---|---|---|
| `window.tile_left` / `window.tile_right` / `window.maximize` | Ctrl+Win+← / → / ↑ | 4-2, `qt-b-window` 브랜치 |
| `session.lock` | Win+L | 15번, `qt-i-lockscreen` 브랜치 |
| `screenshot.full` | Print | 18번, `qt-f-screenshot` 브랜치 |

이번에 구현할 동작:

| ID | 표시 이름 | 기본 키 |
|---|---|---|
| `launcher.toggle` | Open or close the launcher | Win |
| `window.focus_next` | Focus the next window | Alt+F1 |
| `session.quit` | Quit the compositor | Alt+Esc |

## 여쭤본 것과 답 (2026-12-20 05:46 KST)

| 번호 | 질문 | 답 (원문) |
|---|---|---|
| 1 | Win 키만 눌렀다 뗐을 때(다른 키를 같이 누르지 않았을 때) 런처가 열리게 바꿀까요? | ㅇㅇ |
| 2 | Ctrl+Alt+F1~F12 가상 콘솔 전환도 설정앱에서 바꿀 수 있게 할까요, 고정으로 둘까요? | 고정 |
| 3 | 창 안에서만 쓰는 Esc(패널 닫기, 인증 창 취소)는 이번 목록에서 뺄까요? | ㅇㅇ |
| 4 | 한 동작에 키를 여러 개 붙일 수 있게 할까요, 하나만 붙이게 할까요? | 여러개 |

## 결정 기록

### D1. Win 단독 단축키는 뗄 때 실행한다 (답 1)

- Win 키만 눌렀다 뗐고 그 사이 다른 키를 누르지 않았으면 그때 실행한다. 누르는 순간에는 실행하지 않는다.
- 일반화: 수정자 키(Ctrl, Alt, Shift, Win)만으로 된 단축키는 모두 이 방식으로 동작한다.
- 수정자 키 자체는 앱에 그대로 전달한다 (뗄 때 실행되는 단축키는 키를 가로채지 않는다).

### D2. 가상 콘솔 전환은 고정 (답 2)

- Ctrl+Alt+F1~F12는 지금 코드 그대로 고정이고 설정앱 목록에 나오지 않는다.
- 이 키들은 다른 동작에 붙일 수 없다 (설정하면 거부).
- 화면이 잠겨 있어도, 키 캡처 중이어도 동작한다.

### D3. 창 안의 Esc는 범위 밖 (답 3)

- `PanelWindow.qml`, `AuthenticationDialog.qml`의 Esc는 건드리지 않는다.

### D4. 한 동작에 키 여러 개 (답 4)

- 저장 형식과 D-Bus 모두 동작마다 키 목록이다. 설정앱은 키마다 칩 하나와 지우기 버튼을 두고, 키 추가 버튼으로 더 붙인다.
