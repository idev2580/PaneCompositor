# 설계 문서: 입력기 (IME·OSK) — 요구사항 19번

- 관련 요청: `prompts/prompt-20261220-051250-input-method.md` (원문: `prompts/dev-prompt-54.md` 19번, `docs/design/RequirementsPlan.md` 7절 답 7·8)
- 브랜치: `qt-l-input-method` (qt 브랜치에는 마지막에 합친다)
- 상태: 설계안. 사용자 확인 전. 구현하지 않았다.

## 1. 요청 원문

> 19. 입력기 지원 필요. KDE의 Virtual Keyboard 설정과 기본적으로 유사하나, 투트랙으로 분리. IME(KDE의 Virtual Keyboard에 대응)와 OSK(이건 IME는 IME대로 두고 키보드 커서가 들어간, 즉 이제 키보드 입력을 할 어떤 위젯 이벤트 등이 떴을때 진짜 스크린 상에 키보드 띄워줄 프로그램, 나중에 자체구현할 것, Compositor와 통신해서 컴포지터가 가상의 키 입력 생성해주도록 구현)

| 질문 | 답 (원문) |
|---|---|
| 7. 이번에는 OSK 쪽으로 컴포지터가 가상 키 입력을 생성하는 부분만 만들고, 화면 키보드 프로그램은 나중에 자체구현하는 것이 맞나요? | ㅇㅇ 일단은 |
| 8. IME는 설치된 입력기(예: Fcitx 5) 중에서 하나를 고르는 방식이면 되나요? | ㅇㅇ |

## 2. 이번 범위

이번에 만드는 것:

- IME 트랙: 설정 앱에서 설치된 입력기 중 하나(또는 "None")를 고르면, 컴포지터가 그 입력기를 실행하고, 앱의 글자 입력 칸과 입력기를 이어 준다.
- OSK 트랙: 다른 프로그램(나중에 만들 화면 키보드)이 컴포지터에 "이 키를 눌렀다/뗐다"라고 알리면, 컴포지터가 진짜 키보드처럼 키 입력을 만들어 낸다.

이번에 만들지 않는 것 (답 7):

- 화면 키보드 프로그램 자체.
- 글자 입력 칸에 커서가 들어갔을 때 화면 키보드에 "키보드를 띄워라"라고 알리는 부분. 화면 키보드 프로그램을 만들 때 같이 한다.
- KDE Virtual Keyboard 설정의 "Show Virtual Keyboard: Never / With Touch and Tablet / With Touch, Tablet, and Mouse" 선택. 이것은 화면 키보드를 언제 띄우느냐는 설정이라 OSK 트랙이고, 화면 키보드 프로그램과 같이 한다.
- X11 앱(XWayland)의 입력기 연결. XWayland 자체가 17번(K 묶음)이다.

## 3. 읽은 문서

- KDE Virtual Keyboard 설정 화면 소스 (KWin `src/kcms/virtualkeyboard/`: `kcmvirtualkeyboard.cpp`, `ui/main.qml`, `virtualkeyboardsettings.kcfg`)
- KWin이 입력기를 실행하는 부분 (`src/inputmethod.cpp` `startInputMethod`, `src/main_wayland.cpp`)
- Wayland 프로토콜 문서: [text-input-unstable-v3](https://wayland.app/protocols/text-input-unstable-v3), [input-method-unstable-v2](https://wayland.app/protocols/input-method-unstable-v2), [virtual-keyboard-unstable-v1](https://wayland.app/protocols/virtual-keyboard-unstable-v1)
- Fcitx 5 문서: [Using Fcitx 5 on Wayland](https://fcitx-im.org/wiki/Using_Fcitx_5_on_Wayland)
- openSUSE 문서: [SDB:Wayland input methods](https://en.opensuse.org/SDB:Wayland_input_methods)
- 참고 구현: Fcitx 5 `src/frontend/waylandim/waylandimserverv2.cpp`, Sway `sway/input/keyboard.c`, `sway/input/text_input.c`

KDE가 하는 방식 (소스에서 확인):

- 목록: 설치된 `.desktop` 파일 중 `X-KDE-Wayland-VirtualKeyboard=true`가 있는 것만 모은다. 맨 앞에 "None"(입력기 안 씀)을 붙인다. 각 항목은 이름, 아이콘, 설명(Comment)을 보여 준다.
- 저장: `kwinrc`의 `[Wayland]` 그룹 `InputMethod` 키에 고른 `.desktop` 파일 경로를 저장한다.
- 실행: KWin이 그 파일의 `Exec` 명령을 직접 실행한다. 이때 그 입력기 전용 Wayland 연결을 하나 만들어 `WAYLAND_SOCKET` 환경 변수로 넘긴다. 입력기가 비정상 종료하면 다시 띄우고, 짧은 시간에 5번 넘게 죽으면 포기한다.

## 4. 용어

- 글자 입력 프로토콜(text-input-v3): 앱이 "지금 글자 입력 칸에 커서가 있다(enable)/없다(disable)"와 커서 위치를 컴포지터에 알리고, 컴포지터가 앱에 "조합 중인 글자(preedit)", "확정된 글자(commit)"를 보내는 Wayland 규약. GTK3/GTK4와 Qt 6.8.2 이상이 지원한다.
- 입력기 프로토콜(input-method-v2): 입력기(Fcitx 5 등)가 컴포지터에 붙어서, 키보드 입력을 먼저 받고(keyboard grab), 조합한 글자를 컴포지터에 보내는 Wayland 규약. 좌석(seat)마다 입력기는 하나만 붙을 수 있다. 후보 창(한자·일본어 변환 목록 등)도 이 규약의 팝업(input popup surface)으로 띄운다.
- 가상 키보드 프로토콜(virtual-keyboard-v1): 프로그램이 컴포지터에 "이 키를 눌렀다"를 보내면, 컴포지터가 진짜 키보드 입력처럼 처리하는 Wayland 규약. Fcitx 5는 입력기 프로토콜과 함께 이것이 반드시 있어야 동작한다(조합하지 않는 키를 앱에 돌려줄 때 쓴다. Fcitx 5 소스 `waylandimserverv2.cpp`에서 두 가지가 모두 있을 때만 동작하도록 되어 있다).
- 키 코드: Linux 키 번호(`linux/input-event-codes.h`, 예: A 키 = 30). Wayland 키보드 입력이 쓰는 번호와 같다.

## 5. 전체 구조

```
설정 앱 "Input Method" 페이지
   │  목록 조회 / 선택 (D-Bus)
   ▼
데몬 org.pane.Settings.Inputs ── 저장: ~/.config/pane/display-settings.json "input_method"
   │  고른 입력기의 실행 명령 전달 (D-Bus)
   ▼
컴포지터 org.pane.Compositor.Inputs
   ├─ 입력기 실행 (전용 Wayland 연결, WAYLAND_SOCKET)
   ├─ 입력기 프로토콜 + 가상 키보드 프로토콜: 이 입력기 연결에만 보임
   └─ 글자 입력 프로토콜: 모든 앱에 보임
              앱 ⇄ 컴포지터 ⇄ 입력기 사이에서 enable/disable, 조합 글자, 확정 글자를 전달

나중에 만들 화면 키보드 ── org.pane.Compositor.VirtualKeyboard (D-Bus) ──▶ 컴포지터 가상 키보드
```

키 입력 흐름 (물리 키보드와 화면 키보드가 같은 길을 탄다):

```
물리 키보드 키 / 화면 키보드 키(D-Bus)
  → 컴포지터 단축키 처리 (Super, Alt+Esc 등. 처리되면 여기서 끝)
  → 입력기가 키보드를 잡고 있으면(keyboard grab) 입력기로
       → 입력기가 조합: 조합 글자/확정 글자를 컴포지터로 → 글자 입력 칸이 있는 앱으로
       → 입력기가 조합하지 않는 키: 입력기가 가상 키보드 프로토콜로 돌려줌 → 앱으로
  → 입력기가 없거나 키보드를 잡지 않았으면 → 키보드 초점이 있는 앱으로
```

이렇게 하면 화면 키보드는 키만 보내고, 한글 조합 같은 일은 IME가 한다. 원문의 "IME는 IME대로 두고"와 맞는다.

## 6. IME 트랙

### 6.1 설정 앱

- 왼쪽 목록에 "Input Method" 항목을 추가한다.
- 페이지 내용: KDE 설정처럼 "None" + 설치된 입력기 목록. 각 줄에 아이콘, 이름, 설명. 현재 고른 것에 선택 표시.
- 누르면 바로 적용한다 (이 설정 앱의 다른 항목처럼. KDE는 "Apply" 버튼을 누를 때 적용하지만 이 앱은 바로 적용 방식이다).
- 설치된 입력기가 하나도 없으면 "None"만 있고, 그 아래 "설치된 입력기가 없음" 안내를 보여 준다.

### 6.2 데몬 (설정 저장)

- 목록 찾기: XDG 응용 프로그램 디렉터리(`/usr/share/applications`, `~/.local/share/applications` 등)의 `.desktop` 파일 중 `X-KDE-Wayland-VirtualKeyboard=true`인 것. KDE와 같은 기준이라 KDE용으로 나온 입력기 패키지가 그대로 목록에 나온다 (openSUSE 문서에 따르면 Fcitx 5, IBus Wayland).
- `.desktop` 파일 읽기에 쓸 라이브러리: 사용자에게 묻는다 (8절 질문 1).
- 저장: 기존 설정 파일에 `"input_method": "org.fcitx.Fcitx5"`처럼 `.desktop` 파일 이름(확장자 뺀 것)을 저장한다. 기본값은 빈 문자열(= None). KDE는 전체 경로를 저장하지만, 패키지가 파일 위치를 바꿔도 찾을 수 있도록 이름으로 저장한다.
- 적용: 데몬이 시작할 때와 값이 바뀔 때, 고른 입력기의 `Exec` 명령을 인자 목록으로 나눠(Desktop Entry 규격의 `%f` 같은 자리표시자는 뺀다) 컴포지터에 보낸다. 저장된 입력기가 더 이상 설치돼 있지 않으면 None으로 동작한다 (저장값은 지우지 않는다).

### 6.3 컴포지터

- 실행: 받은 명령을 KWin처럼 실행한다. 입력기 전용 Wayland 연결을 만들어 `WAYLAND_SOCKET`으로 넘긴다. 입력기가 비정상 종료하면 다시 띄우고, 짧은 시간에 5번 넘게 죽으면 멈추고 로그를 남긴다 (KWin과 같은 규칙). None으로 바꾸면 끈다. 컴포지터가 끝날 때 같이 끈다.
- 입력기 프로토콜과 가상 키보드 프로토콜은 이 전용 연결에만 보이게 한다. 다른 앱은 이 둘을 볼 수 없다. 이유: KDE도 고른 입력기에만 입력기 기능을 준다. 아무 앱이나 다른 앱에 키를 넣거나 입력을 가로챌 수 없게 한다. 결과: 터미널에서 `fcitx5`를 손으로 띄우면 동작하지 않고, 설정 앱에서 골라야 동작한다.
- 글자 입력 프로토콜은 모든 앱에 보이게 한다.
- 앱 ↔ 입력기 전달 (Sway와 같은 동작):
  - 키보드 초점이 바뀌면, 새 초점 창의 앱에 "글자 입력 대상이 됨(enter)", 이전 앱에 "벗어남(leave)"을 보낸다. 셸의 패널(Wi-Fi 암호 입력 칸 등)도 키보드 초점을 받으면 똑같이 동작한다.
  - 앱이 enable하면 입력기에 활성화(activate)와 주변 글자, 입력 칸 종류(일반/비밀번호/숫자 등)를 보낸다. disable하면 비활성화한다.
  - 입력기가 보낸 조합 글자·확정 글자·지울 글자를 초점 앱에 보낸다.
  - 입력기가 키보드를 잡으면(keyboard grab) 5절 흐름대로 키를 입력기에 먼저 보낸다. 입력기 자신이 가상 키보드로 돌려준 키는 다시 입력기로 보내지 않는다(무한 반복 방지).
  - 후보 창(input popup surface): 앱이 알려 준 커서 위치 바로 아래에 띄운다. 화면 밖으로 나가면 위쪽으로 옮긴다. 셸 패널 위에도 보이도록 가장 위 레이어에 둔다. 입력기가 비활성화되면 숨긴다.

### 6.4 앱 쪽 동작 범위 (문서 기준)

- GTK3/GTK4 앱(Firefox 포함): 글자 입력 프로토콜로 바로 동작한다. 환경 변수(`GTK_IM_MODULE`)를 설정하지 않는다 (Fcitx 문서의 KDE·Sway 안내와 같다).
- Qt 앱: Qt 6.8.2 이상은 글자 입력 프로토콜(v3)로 동작한다. `QT_IM_MODULE`도 설정하지 않는다.
- Chromium/Electron: 실행 옵션 `--enable-wayland-ime --wayland-text-input-version=3`이 있어야 한다 (Fcitx 문서). 컴포지터가 대신 해 줄 수 없다.
- 입력기 프로토콜 v1만 지원하는 입력기(IBus Wayland, Maliit)는 목록에는 나오지만 동작하지 않는다. wlroots는 입력기 프로토콜 v1을 제공하지 않는다. KDE용 Fcitx 5는 v2도 지원하므로 동작한다.

## 7. OSK 트랙: 컴포지터 가상 키 입력

- 컴포지터 D-Bus에 새 인터페이스 `org.pane.Compositor.VirtualKeyboard`를 둔다 (서비스 `org.pane.Compositor.Inputs`, 경로 `/org/pane/Compositor/VirtualKeyboard`). 이 프로젝트는 프로세스 사이 통신을 모두 D-Bus로 한다(`docs/Dbus.md`). 화면 키보드도 D-Bus로 컴포지터에 키를 요청한다.
- 메서드:

| 메서드 | 동작 |
|---|---|
| `PressKey(u key) → b` | 키 코드 `key`를 누른 것으로 만든다. 잘못된 키 코드면 `false` |
| `ReleaseKey(u key) → b` | 키 코드 `key`를 뗀 것으로 만든다 |
| `ReleaseAllKeys()` | 이 호출자가 누르고 있는 키를 모두 뗀다 |

- 컴포지터는 내부에 가상 키보드 장치 하나("Pane Virtual Keyboard")를 만들고, 받은 키를 물리 키보드와 똑같이 처리한다. 5절 흐름대로 단축키, IME, 앱 순서로 간다. Shift 같은 조합 키도 그냥 키로 누르고 뗀다.
- 키 배치(keymap)는 물리 키보드와 같다.
- 화면 키보드 프로그램이 키를 누른 채로 죽거나 끊기면(D-Bus 연결이 사라지면) 그 프로그램이 누르고 있던 키를 컴포지터가 모두 뗀다. 키가 눌린 채로 남지 않게 한다.

## 8. 사용자에게 물을 것

1. 설치된 입력기 목록을 만들 때 `.desktop` 파일을 읽는 라이브러리
   - GIO (`GDesktopAppInfo`): 셸이 앱 목록에 이미 쓰고 있다. 새 패키지가 필요 없다.
   - KF6 KService (`KApplicationTrader`): KDE 설정 화면이 실제로 쓰는 것. 새 빌드 패키지 `kf6-kservice-devel`이 필요하다.

## 9. 바뀌는 파일 (예정)

- 컴포지터: 새 클래스 `TextInputRelay`(앱 ↔ 입력기 전달), `InputMethodProcess`(입력기 실행·재시작), `InputPopup`(후보 창 배치), `VirtualKeyboard`(D-Bus 가상 키 입력). `Keyboard.cpp`(키 흐름에 IME 단계 추가), `Server.cpp`(프로토콜 생성, 초점 변경 시 알림), `InputDbus.cpp`(`SetInputMethod`, VirtualKeyboard 인터페이스).
- 데몬: `InputService`(`ListInputMethods`, `GetInputMethod`, `SetInputMethod`, `InputMethodChanged`), `InputClient`(컴포지터에 실행 명령 전달), `SettingsStore`(`input_method`).
- 설정 앱: `InputSettingsClient`, 새 페이지 `InputMethodDetail.qml`, `SettingsSidebar.qml`, `Main.qml`.
- 문서: `docs/Dbus.md`, `docs/display/CompositorInputsDbus.md`, `docs/display/SettingsInputsDbus.md`, `Readme.md`.

D-Bus 추가 (요약):

| 위치 | 추가 |
|---|---|
| `org.pane.Compositor.Inputs` | `SetInputMethod(as command) → b` (빈 목록 = 끔), `GetInputMethod() → as` |
| `org.pane.Compositor.VirtualKeyboard` | 7절 표 |
| `org.pane.Settings.Inputs` | `ListInputMethods() → a(ssss)` (이름 ID, 표시 이름, 설명, 아이콘), `GetInputMethod() → s`, `SetInputMethod(s id) → b`, `InputMethodChanged()` |

다른 묶음과 겹치는 곳: J 묶음(단축키)이 `Keyboard.cpp`를, D 묶음(설정 앱)이 `SettingsSidebar.qml`·`Main.qml`을 고친다. qt 브랜치에 합칠 때 맞춘다.

## 10. 확인 방법

- 미니PC에서 빌드한다. 미니PC에 설치된 입력기(Fcitx 5 등)를 먼저 확인하고, 없으면 zypper 명령을 정리해 드린다.
- 미니PC에서 headless 컴포지터를 띄우고:
  1. 설정 앱 "Input Method" 페이지 캡처 (목록과 선택 표시).
  2. Fcitx 5(한글)를 고른 뒤 GTK 앱과 Qt 앱의 입력 칸에 가상 키 입력(D-Bus `PressKey`/`ReleaseKey`)으로 한/영 전환과 `gksk`를 넣고, "한" 등이 조합·확정되어 보이는 화면을 캡처한다. 이것으로 OSK 트랙(가상 키 입력)과 IME 트랙이 함께 확인된다.
  3. 후보 창(한자 변환)이 커서 아래에 뜨는 화면 캡처.
  4. 가상 키를 누른 상태로 호출 프로세스를 끊었을 때 키가 떼어지는지 확인.
- 캡처는 줄이지 않은 PNG로 스레드에 첨부한다.
- 단위 테스트: `.desktop` 파일 목록·`Exec` 나누기, 저장값 읽기/쓰기, 가상 키 누름 상태 관리.
