# 잠금화면 설계 (요구사항 15번, 묶음 I)

2026-12-20 qt-integration에서 전원·단축키·스크린샷과 연동했다. [통합 결과](Integration.md)를 참조한다.

## 원문

요구사항 15번 (`prompts/dev-prompt-54.md`):

> 잠금화면 구현 필요. 잠금화면 전용 PIN 설정 기능도 필요. 당연히 잠금화면도 단축키(Win+L) 존재

질문 답 (`docs/design/RequirementsPlan.md` 7절):

> 3. 둘 다인데, 비밀번호 모드랑 PIN 모드 둘 다 있게 해. PIN 설정 안하면 비밀번호가 기본, 설정하면 PIN 우선
>
> 4. 그건 설정에 따라 달라져야 해. 화면 끌 때 잠금 옵션이 있어야 하고, 화면 자동끄기랑 자동잠금도 있어야 해.

관련 지침: 1번(모든 설정은 설정앱에서), 10번(아이콘 없는 버튼은 없는 버튼), 16번(모든 단축키는 설정앱에서 커스텀), 14번(전원버튼 화면 끄기와 맞물림).

## 1. 원문에서 정해진 것

| 항목 | 내용 |
|---|---|
| 잠금 해제 방법 | 비밀번호 모드와 PIN 모드 둘 다 |
| 기본 모드 | PIN을 설정하지 않았으면 비밀번호, 설정했으면 PIN이 우선 |
| PIN 설정 | 잠금화면 전용 PIN을 설정하는 기능 (설정앱) |
| 단축키 | Win+L. 16번 단축키 구조에 올려서 설정앱에서 바꿀 수 있게 |
| 설정 | 화면 끌 때 잠금 옵션, 화면 자동끄기, 자동잠금 |

## 2. 구조

```
 Win+L / 화면 꺼진 뒤 N초(설정) / 절전 전 / D-Bus Lock()
            │
            ▼
   컴포지터 Server::lockSession()
            │  pane-lockscreen 프로세스를 띄움
            ▼
   pane-lockscreen (Qt Quick)
     ├─ ext-session-lock-v1 로 잠금 요청 → 컴포지터가 모든 창을 가리고 입력을 막음
     ├─ 출력(모니터)마다 잠금 화면 표면을 만듦
     ├─ PIN 확인: ~/.config/pane/lockscreen-pin 의 해시와 비교
     ├─ 비밀번호 확인: PAM (서비스 이름 pane-lockscreen)
     └─ 맞으면 unlock_and_destroy 를 보내고 종료
```

### 2.1 잠그는 방법: ext-session-lock-v1

- ext-session-lock-v1은 Wayland 표준 잠금 프로토콜이다 (wayland-protocols staging). wlroots에 컴포지터 쪽 구현(`wlr_session_lock_manager_v1`)이 들어 있다.
- 프로토콜이 보장하는 것 (프로토콜 문서 원문 요지):
  - 잠긴 동안 컴포지터는 일반 앱의 화면을 그리지 않고 입력도 보내지 않는다. 잠금 화면 표면만 보인다.
  - 잠금 프로그램이 죽어도 잠금은 풀리지 않는다.
  - 모든 출력에 잠긴 화면이 실제로 그려진 뒤에야 `locked` 이벤트를 보낸다. 잠금 순간에 창 내용이 비치지 않는다.
- 컴포지터가 할 일:
  - 잠긴 동안 창, 상단 바, 런처, 제어 패널을 모두 숨기고 출력마다 검은 바탕을 깐 뒤 그 위에 잠금 화면 표면만 올린다.
  - 키보드, 포인터, 터치 입력을 잠금 화면 표면에만 보낸다.
  - 잠긴 동안 단축키는 가상 터미널 전환(Ctrl+Alt+F1~F12)만 동작한다. Alt+Escape(컴포지터 종료)도 막는다. 막지 않으면 TTY에서 띄운 경우 컴포지터를 끄고 로그인된 셸로 돌아가 잠금을 우회할 수 있다.
  - 잠금 프로그램이 죽으면 검은 화면으로 잠긴 상태를 유지하고 pane-lockscreen을 다시 띄운다.
  - 잠금 프로토콜은 컴포지터가 직접 띄운 pane-lockscreen만 쓸 수 있게 한다. 다른 앱이 가짜 잠금 화면을 띄워 비밀번호를 받아 가는 것을 막기 위해서다.
  - 같은 이유로 pane-lockscreen은 환경변수나 PATH로 찾지 않고, pane-compositor 옆 파일이나 설치 경로(`CMAKE_INSTALL_FULL_BINDIR`)만 실행한다.
- Qt 쪽: Qt와 LayerShellQt에는 ext-session-lock-v1 지원이 없다. 찾아본 외부 라이브러리는 7절 1번에 적었다. 직접 만들었다(`lockscreen/src/SessionLockIntegration.cpp`).

### 2.2 비밀번호 확인: PAM

- 잠금 프로그램이 PAM으로 현재 사용자의 비밀번호를 확인한다. KDE 잠금화면(kscreenlocker)도 같은 방식이다.
- PAM 서비스 파일 `pane-lockscreen`을 설치한다 (내용: `auth include common-auth`, `account include common-account`; 쓰는 것은 auth뿐). openSUSE는 `/usr/lib/pam.d/`에 둔다.
- 설치하지 않고 빌드 폴더에서 실행하면 그 파일이 없다. 그때는 KDE의 `kde` 서비스(openSUSE: `auth include common-auth`), 그것도 없으면 `login` 서비스를 쓴다. 설정 데몬의 PIN 설정·해제용 비밀번호 확인도 같은 순서를 쓴다. 잠금 화면은 비밀번호가 맞으면 `pam_setcred(PAM_REFRESH_CRED)`로 자격(Kerberos 등)을 갱신한다.

### 2.3 PIN

- 저장: PIN 자체는 저장하지 않고 해시만 `~/.config/pane/lockscreen-pin`에 저장한다. 파일 권한 0600. 해시는 libxcrypt의 `crypt` (yescrypt 방식).
- 확인: 잠금 프로그램이 입력한 PIN을 같은 방식으로 해시해서 비교한다.
- 설정, 변경, 해제: 설정앱의 잠금 화면 페이지에서 한다. 실제 파일 쓰기는 설정 데몬이 한다 (데몬이 모든 설정의 단일 소유자라는 기존 규칙).
- 파일이 없으면 PIN 미설정, 즉 비밀번호 모드가 기본이다.
- 파일이 이 사용자 소유가 아니거나 그룹·다른 사용자 권한이 있거나(0600이어야 함), 해시 방식이 약하면(DES, MD5 등) 무시한다. 무시하면 PIN이 없는 것으로 본다(잠금 화면은 비밀번호 모드, 설정앱은 "Not set").
- PIN 최대 32자리는 구현상의 상한이다(사용자 요구 아님).

### 2.4 설정 (설정 데몬 `org.pane.Settings.Lock`, 저장 `~/.config/pane/` JSON)

| 설정 | 값 | 기본값 |
|---|---|---|
| 화면 끌 때 잠금 | 켬/끔 + 꺼진 뒤 N초(0 = 즉시, 최대 3600: 구현상의 상한, 사용자 요구 아님). 켜면 화면이 꺼지고 N초 뒤에 잠근다 (7절 답 9, 결정 "하나로") | 켬, 0초 (제안. 기본값에 대한 사용자 답은 없음) |
| PIN | 설정됨/안 됨 (설정, 변경, 해제) | 안 됨 |
| 화면 자동끄기 | 이 페이지에 없음. 전원 설정 페이지(qt-e-power 브랜치)에 둔다 (7절 답 7) | |

- N초가 지나기 전에 화면이 다시 켜지면 잠그지 않는다.
- "화면 끌 때 잠금"은 화면 자동끄기로 꺼질 때와 전원 버튼으로 끌 때(14번) 모두에 적용한다.
- 화면이 꺼져 있는 동안 설정을 바꾸면 새 N초를 화면이 꺼진 시각부터 잰다.
- 마지막 입력으로부터 재는 시간과 입력이 오면 화면을 켜는 것은 화면 자동끄기의 일이라 전원 쪽(qt-e-power 브랜치)에 있다. 영상 재생 중 꺼짐 방지(idle-inhibit)는 qt-e-power 브랜치에도 아직 없다(그 브랜치 `docs/design/Power.md`).
- 데몬이 저장하고, 컴포지터에 `org.pane.Compositor.Session`으로 적용한다. 기존 Display, Inputs와 같은 흐름이다.

### 2.5 단축키 Win+L

- 16번 단축키 구조(qt-j-shortcuts 브랜치)에 "잠금" 동작으로 올린다. 기본값 Win+L.
- 이 브랜치만 놓고 보면 Super 키는 누르는 순간 런처를 열어서, Win+L을 누르면 런처가 먼저 열린다. qt-j-shortcuts 브랜치는 Super 단독 단축키를 "뗐을 때, 그 사이에 다른 키가 없었으면" 실행하도록 이미 바꿨다(`Shortcuts::handleModifierRelease`, `cancelModifierOnly`). 합치면 Win+L은 잠그기만 한다.

### 2.6 화면 끄기와 전원 스레드(14번, qt-e-power 브랜치)

- 화면을 끄고 켜는 기능은 전원 버튼(14번)과 화면 자동끄기가 같이 쓴다. 한 곳에 하나만 만든다. 전원 스레드와 맞춘다.

## 3. 잠금 화면 모습 (시안)

배경은 지금 상단 바와 런처의 바탕색(#181a20), 강조색은 지금 셸 색을 썼다. 지금은 고정색이다. 색상 Scheme(23번)이 합쳐지면 그 색을 따르게 바꾼다.

- A. PIN 모드: `docs/design/lockscreen/lock-pin.png`, 세로 화면 `lock-pin-portrait.png`
- B. 비밀번호 모드: `docs/design/lockscreen/lock-password.png`
- 설정앱 잠금 화면 페이지: `docs/design/lockscreen/settings-lock.png` (7절 답과 결정을 반영한 실제 화면 캡처. 처음 시안은 답을 받기 전 것이라 바꿨다)

화면 구성:

- 시계(HH:mm)와 날짜. 날짜 형식은 22번(YYYY-MM-DD(Day))을 따른다.
- 사용자 사진(`~/.face.icon`, `~/.face`, `/var/lib/AccountsService/icons/사용자`, 없으면 기본 아이콘)과 사용자 이름.
- PIN 모드: 입력칸(점으로 표시)과 숫자 패드(0~9, 지우기 아이콘). 숫자 키는 숫자 자체가 아이콘 역할이다(7절 답 2 "시안대로 가"에 따름). 확인은 화살표 아이콘 버튼. 실제 키보드 숫자와 Enter도 받는다.
- 비밀번호 모드: 입력칸, 보기/숨기기 아이콘(눈), 확인 화살표 아이콘.
  - 눈 아이콘을 짧게 터치하고 안에서 손을 떼면 비밀번호를 1초 동안만 표시한다. 길게 터치하거나 오른쪽 버튼을 누르면 표시하지 않는다. 마우스 왼쪽 버튼으로는 누르고 있는 동안에만 표시한다. 누름 취소·포커스 상실·화면 숨김·새 입력·제출 시에는 즉시 가린다. PIN은 표시하지 않는다.
- 틀리면 입력칸 아래에 빨간 글씨로 "Incorrect PIN" / "Incorrect password".
- 아래쪽 모드 전환 버튼(열쇠 아이콘 "Use password", 숫자패드 아이콘 "Use PIN"). PIN이 설정됐을 때만 보인다.
- 손가락으로 누르는 버튼은 44px 이상으로 만들었다(시안의 36px 버튼을 키웠다. 사용자 요구가 아니라 구현 판단). 화면 높이가 모자라면 모드 전환 버튼 위 공간에 맞게 가운데 묶음을 0.85배까지 줄인다. 이때 숫자 키(52px)는 44px 이상이지만 보기·확인 버튼(44px)은 약 37px가 되고, 창 높이가 약 600px보다 낮으면 0.85배로도 모자라 가운데 묶음이 모드 전환 버튼에 닿을 수 있다.

## 4. 새로 생기는 것

| 위치 | 내용 |
|---|---|
| `lockscreen/` (새 프로그램 `pane-lockscreen`) | Qt Quick 잠금 화면, ext-session-lock-v1 클라이언트, PAM, PIN 확인 |
| `compositor/` | `SessionLock` (ext-session-lock-v1 처리, 잠긴 동안 숨김과 입력 차단), `ScreenOffLock` (화면 꺼진 뒤 N초에 잠금), `SleepLock` (절전 전 잠금), `LockscreenProcess` (pane-lockscreen 실행, 죽으면 다시 실행), `SessionDbus` (`org.pane.Compositor.Session`), `TestInput` (아래 5절) |
| `settings-daemon/` | `LockService` (`org.pane.Settings.Lock`), PIN 해시 파일 쓰기 |
| `settings-application/` | 사이드바 "Lock Screen" 페이지 |
| `docs/Dbus.md` | 새 인터페이스 두 개 추가 |
| 빌드 의존 | `pam-devel`, `libxcrypt-devel`, `qt6-waylandclient-private-devel`, `qt6-base-private-devel` (미니PC에 설치됨). Qt 6.9 이상. 설정 데몬이 `pane-lockscreen-auth`를 쓰므로 `PANE_BUILD_LOCKSCREEN`을 끄면 `PANE_BUILD_SETTINGS_DAEMON`도 꺼야 한다(안 끄면 CMake 설정 단계에서 오류로 멈춘다) |

## 5. 확인 방법

- 미니PC에서 빌드한다.
- 미니PC에서 headless 컴포지터를 띄우고 가상 키·포인터 입력을 넣어 확인하고 화면을 캡처한다: 잠그기(Win+L), 창이 안 보이는지, 틀린 비밀번호·PIN, 맞는 PIN, 모드 전환, 해제 직후 다시 잠그기, pane-lockscreen 강제 종료 후에도 잠긴 상태 유지와 재시작 후 해제, 잠금 중 화면 회전. 화면 끌 때 잠금은 qt-e-power 브랜치와 합친 뒤에 확인한다. 실제 터치는 태블릿에서 확인한다.
- 결과 캡처 이미지는 보고에 그대로 첨부한다.
- 시험용 입력: 컴포지터를 `PANE_TEST_INPUT=1`로 띄우면 `TestInput`이 가상 키보드, 가상 포인터, 화면 캡처(screencopy) 프로토콜을 모든 앱에 연다. wtype, wlrctl, grim이 이걸 쓴다. 이때는 키보드·포인터 기능을 늘 켜 둬서 wtype·wlrctl을 실행할 때마다 첫 입력이 버려지지 않게 한다. 실제 세션에서는 이 변수를 절대 켜지 않는다(아무 앱이나 잠금 화면에 키를 넣을 수 있게 된다).

## 6. 확인 결과

- 2026-12-20, 185cc23 기준, 미니PC headless(1280x720, 가상 키보드·포인터): 5절의 항목(움직이지 않은 첫 클릭, 해제 19ms 뒤 재잠금 포함)을 캡처로 확인했다. 그 뒤 작은 수정(종료 시 기다리지 않기, 경고 한 번만, 초 입력 지연 적용 등)은 빌드와 테스트로만 확인했다. 태블릿의 실제 터치·키보드로는 아직 확인하지 않았다.

## 7. 여쭤본 것과 답 (2026-12-20)

| 번호 | 질문 | 답 (원문) |
|---|---|---|
| 1 | Qt용 잠금 프로토콜 라이브러리 qt-session-lock(GPL-3.0)을 쓸까요, 직접 만들까요? | 다른 건 없어? 직접 만드는게 나아보이는데? |
| 2 | PIN이 설정돼 있을 때 잠금 화면에서 비밀번호로 바꾸는 버튼을 둘까요? | 디자인 잘했어. 시안대로 가 |
| 3 | PIN을 설정·변경·해제할 때 계정 비밀번호를 먼저 확인할까요? | ㅇㅇ |
| 4 | PIN은 숫자만, 4자리 이상으로 할까요? | ㅇㅇ |
| 5 | 여러 번 틀리면 잠시 입력을 막을까요? | 일단 빼 |
| 6 | 절전(Suspend)에 들어갈 때 자동으로 잠글까요? | ㅇㅇ |
| 7 | 화면 자동끄기 시간 설정은 잠금 화면 페이지와 전원 설정 페이지 중 어디에? | 전원 |
| 8 | 모니터가 여러 개면 입력칸과 숫자 패드는 기본 모니터에만? | 아니? 전부 띄워 |
| 9 | 자동잠금 시간은 "마지막 입력 후 N분"과 "화면이 꺼진 뒤 N분" 중 무엇으로? | 꺼진 후 N초 단위로 설정 |

반영:

- 1: 다른 라이브러리를 더 찾아 보고했다(Quickshell의 WlSessionLock, quicklock 등). 직접 만든다.
- 2: 시안 그대로. PIN이 설정되면 "Use password" 버튼을 둔다.
- 3: 설정앱에서 PIN을 설정·변경·해제할 때 계정 비밀번호를 먼저 확인한다(설정 데몬이 PAM으로 확인).
- 4: PIN은 숫자만, 4자리 이상.
- 5: 틀린 횟수 제한은 넣지 않는다.
- 6: 절전에 들어가기 전에 잠근다(logind의 PrepareForSleep 신호, 절전 지연 잠금(delay inhibitor)을 잡아 잠긴 화면이 그려진 뒤 절전).
- 7: 화면 자동끄기 시간은 설정앱 전원 페이지(14번, qt-e-power 브랜치)에 둔다. 잠금 화면 페이지에는 두지 않는다.
- 8: 모든 모니터에 시계, 사용자, 입력칸, 숫자 패드를 다 띄운다.
- 9: 자동잠금은 화면이 꺼진 뒤 N초로, 초 단위로 설정한다. 마지막 입력 기준 자동잠금은 두지 않는다.
- 10(결정 카드, "화면 끌 때 잠금"과 자동잠금을 따로 둘지 하나로 둘지): 답 "하나로: 켜면 꺼진 뒤 N초에 잠금". 설정 하나(켬/끔 + N초, 0 = 즉시)로 둔다.

## 8. 통합 전 작성한 병합 계획 (이력)

- 단축키(qt-j-shortcuts): `compositor/src/ShortcutActions.cpp`의 `shortcutActions()`에 `{"session.lock", "Lock the screen", {"Super+l"}, [](Server& server) { server.lockSession(); }}`를 넣고, 합칠 때 충돌하는 파일: qt-j-shortcuts와 `Server.cpp`, `Keyboard.cpp`; qt-e-power와 `Server.cpp`, `Server.hpp`, `Touch.hpp`, `Wlroots.hpp`, `docs/Dbus.md`; qt-f-screenshot와 `Server.cpp`, `docs/Dbus.md`. `Keyboard.cpp`가 충돌하면 qt-j-shortcuts 쪽(`handlePress`, `handleVtSwitch`)을 택한다. 이 브랜치의 임시 Win+L 처리와 잠금 중 차단은 그쪽 구조로 옮긴다. `Shortcuts::run()`과 `Shortcuts::startCapture()` 첫 줄에 `if (server_.sessionLocked()) return false;`를 넣는다(그 브랜치 문서의 `Server::isLocked`는 이 브랜치의 `Server::sessionLocked`). `Server::lockSession()`에서 `shortcuts().cancelCapture()`를 부른다. 단축키를 받는 중에 자동으로 잠기면, 잠금 화면에 친 첫 글자가 단축키로 잡혀 설정앱으로 D-Bus에 실려 나가기 때문이다.
- 전원(qt-e-power): `PowerManager::setScreenOff` 끝의 `server_.emitScreenOffChanged(off)` 자리에서 `server_.screenOffChanged(off)`도 부른다. 덮개를 닫아 화면을 끄는 길(`handleLidSwitch` → `lidOff_` → `refreshOutputs()`)은 `setScreenOff`를 거치지 않으므로, 켜진 화면이 하나도 남지 않을 때 `screenOffChanged(true)`, 다시 켜질 때 `screenOffChanged(false)`를 부를지 합칠 때 정한다(이 경우를 "화면 끌 때"에 넣을지는 사용자 답이 없다).
- 스크린샷(qt-f-screenshot): `Server::filterGlobal`에서 `screencopyAccess_->allowsGlobal(...) && sessionLock_->allowsGlobal(...)`로 합친다. `TestInput`의 screencopy 생성은 뺀다. 이때 `PANE_TEST_INPUT=1`이면 `ScreencopyAccess`가 모든 클라이언트에 screencopy를 허용하게 한다(5절 시험 방법이 grim을 쓴다). 필터는 `(!screencopyAccess_ || screencopyAccess_->allowsGlobal(...)) && (!sessionLock_ || sessionLock_->allowsGlobal(...))`로 null을 확인한다. 잠긴 동안에는 화면 캡처 요청도 거절한다: `ScreenshotDbus::methodTakeFullScreen` 첫 줄에서 `server_.sessionLocked()`이면 에러로 답한다. `wl_display_set_global_filter`는 한 번만 부르고, `sessionLock_`과 `screencopyAccess_`가 둘 다 만들어진 뒤에 둔다(qt-f-screenshot은 `Server.cpp` 앞쪽에서 부른다).
- 단축키(qt-j-shortcuts)의 Super 단독 = 뗄 때 실행은 그대로 둔다. 이 브랜치 `Keyboard.cpp`의 "누르면 런처" 처리는 합칠 때 그쪽 것으로 바뀐다.
