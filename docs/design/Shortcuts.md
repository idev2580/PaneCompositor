# 설계 문서: 단축키 커스텀 (요구사항 16번, 묶음 J)

- 관련 요청: `prompts/dev-prompt-54.md` 16번 "모든 단축키는 커스컴 가능해야 함. 설정앱."
- 분류와 답: `docs/design/RequirementsPlan.md` 7절 답 5 "기존 단축키까지만 일단 구현"
- 브랜치: `qt-j-shortcuts` 브랜치 (qt 브랜치에서 갈라짐, qt 브랜치에는 아직 합치지 않음)
- 상태: 설계안. 사용자 확인 전. 아래 "여쭤볼 것"의 답을 받으면 결정 기록에 옮긴다.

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

- `ShortcutAction` 목록: 동작 하나 = 동작 ID, 표시 이름, 기본 키 목록, 잠긴 동안에도 동작하는지 여부, 실행 함수. 기본값의 단일 출처는 컴포지터다.
- 잠금 (15번과 맞춤): 단축키를 실행하는 곳은 `ShortcutTable`의 실행 함수 한 곳뿐이다. 그 자리에서 화면이 잠겨 있고 동작이 "잠긴 동안에도 동작"이 아니면 실행하지 않는다. "잠긴 동안에도 동작"은 VT 전환만 켠다. 잠긴 동안에는 키 캡처도 시작하지 않는다. 잠금 여부 확인 함수(`Server::isLocked`)는 `qt-i-lockscreen` 브랜치가 만든다.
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
| `ListActions() → a(ssasas)` | 동작 ID, 표시 이름, 기본 키 목록, 현재 키 목록 |
| `SetKeys(s id, as keys) → b` | 한 동작의 키 목록 교체. 형식 오류나 다른 동작과 겹치면 거부 |
| `StartCapture() → b` / `CancelCapture()` | 키 캡처 시작/취소 |
| `Captured(s key)` | 캡처된 키 조합 |
| `ShortcutsChanged()` | 키 목록이 바뀜 |

데몬 `org.pane.Settings.Shortcuts` (`/org/pane/Settings/Shortcuts`):

| 메서드/시그널 | 설명 |
|---|---|
| `GetShortcuts() → a(ssasas)` | 컴포지터 `ListActions`를 그대로 전달 |
| `SetShortcut(s id, as keys) → b` | 컴포지터에 적용, 성공하면 저장 |
| `ResetShortcut(s id) → b` | 저장값을 지우고 기본값으로 적용 |
| `StartCapture() → b` / `CancelCapture()` / `Captured(s)` | 컴포지터에 그대로 전달 |
| `ShortcutsChanged()` | 변경 알림 |

### 설정앱

- 사이드바에 "Shortcuts" 항목 추가.
- 동작별 한 줄: 표시 이름, 현재 키(칩 모양), 버튼. 버튼은 모두 아이콘 버튼이다 (아이콘 없는 버튼은 없는 버튼 취급 규칙).
  - 키 추가: `list-add` 아이콘 → 캡처 시작
  - 키 지우기: 키 칩 옆 `edit-delete` 아이콘
  - 기본값으로: `edit-undo` 아이콘 (기본값과 다를 때만 활성)
- 캡처 중에는 "키를 누르세요" 표시와 취소 버튼(`dialog-cancel` 아이콘).
- 겹침: 입력한 키가 다른 동작에 이미 쓰이면 "이 키는 ○○에 쓰이고 있습니다" 를 보여 주고, 옮기기(`dialog-ok-apply` 아이콘) 또는 취소를 고르게 한다. 옮기면 원래 동작에서 그 키를 빼고 새 동작에 넣는다.

### 동작 추가 방법 (다른 스레드용)

컴포지터의 동작 목록 파일 한 곳에 `{ID, 표시 이름, 기본 키, 실행 함수}` 한 줄을 추가한다. 데몬과 설정앱은 고칠 필요가 없다.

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
| `vt.switch_1` ~ `vt.switch_12` | Switch to virtual console N | Ctrl+Alt+F1 ~ F12 (질문 2의 답에 따름) |

## 여쭤볼 것

1. 지금 런처는 Win 키를 누르는 순간 열린다. 이대로면 나중에 Win+L, Ctrl+Win+화살표를 누를 때마다 런처가 같이 열린다. KDE처럼 "Win 키만 눌렀다 뗐을 때(다른 키를 같이 안 눌렀을 때)" 열리게 바꿀까요?
2. Ctrl+Alt+F1~F12 가상 콘솔 전환도 설정앱에서 바꿀 수 있게 할까요, 고정으로 둘까요?
3. 창 안에서만 쓰는 Esc(패널 닫기, 인증 창 취소)는 전역 단축키가 아니라서 이번 목록에서 뺄까요?
4. 한 동작에 키를 여러 개 붙일 수 있게 할까요 (예: 스크린샷 = Print 와 다른 키 둘 다), 하나만 붙이게 할까요?

## 결정 기록

(답을 받으면 여기에 적는다.)
