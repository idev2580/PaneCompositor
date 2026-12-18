# 설계 문서: polkit 인증 에이전트 (pane-polkit-agent)

- 관련 요청: `prompts/dev-prompt-42.md`
- 기준 브랜치: `qt`
- 상태: 1차 구현 (2026-12-19). 결정이 내려질 때마다 이 문서의 "결정 기록"에 추가한다.

## 배경

polkit은 권한이 필요한 동작(예: NetworkManager에 "모든 사용자용" 연결 추가,
`org.freedesktop.NetworkManager.settings.modify.system`, 기본 정책 `auth_admin_keep`)을 요청받으면
로그인 세션의 "인증 에이전트"가 사용자에게 비밀번호를 묻는다. polkit(8) 문서: 인증 에이전트는 세션마다 하나씩
"provided and started by the user's graphical environment". Pane 세션에는 에이전트가 없어서 비밀번호를 물을 곳이 없었고,
그런 동작은 권한을 얻지 못했다.
(사용자 요청: "인증창 기능부터 그럼 만들어야지", 2026-12-19)

## 구조

```
polkitd (시스템 버스)
  └─ initiateAuthentication ─▶ pane-polkit-agent
                                ├─ AuthenticationListener  (PolkitQt1::Agent::Listener)
                                │    └─ PolkitQt1::Agent::Session ─▶ polkit-agent-helper-1 (PAM)
                                ├─ AuthenticationRequest   (QML에 보이는 상태와 사용자 동작)
                                └─ AuthenticationWindow    (layer-shell overlay 창, ui/AuthenticationDialog.qml)
컴포지터 ─ PolkitAgentProcess ─ 실행/종료
```

## 결정 기록

각 항목: 결정 / 이유 / 결정일.

### P1. polkit-qt-1 (PolkitQt6-1)을 쓴다

- 결정: polkit 에이전트 API는 KDE의 polkit-qt-1(`PolkitQt6-1::Agent`)로 구현한다.
- 이유: KDE의 polkit-kde-agent-1과 LXQt의 lxqt-policykit이 모두 이 라이브러리를 쓴다
  (lxqt-policykit `CMakeLists.txt`: `find_package(PolkitQt6-1 REQUIRED)`). 이미 KDE 라이브러리를 쓰기로 했다(ControlPanel D8/D9).
  패키지: openSUSE `libpolkit-qt6-1-devel`, Fedora `polkit-qt6-1-devel`. (사용자 결정, 2026-12-19)
- 결정일: 2026-12-19

### P2. 별도 프로그램으로 두고 컴포지터가 실행한다

- 결정: `pane-polkit-agent`라는 별도 실행 파일로 만들고, 컴포지터가 셸 다음에 `ChildProcess`로 실행한다
  (`PolkitAgentProcess`). 실행에 실패해도 컴포지터는 계속 동작한다.
- 이유: 비밀번호가 이 프로세스 안에서만 PAM 도우미로 전달되고, 세션 D-Bus를 거쳐 다른 프로세스로 가지 않는다.
  KDE, LXQt도 에이전트를 별도 프로그램으로 둔다. 에이전트가 없으면 인증이 필요한 동작만 거부될 뿐 세션은 쓸 수 있으므로
  설정 데몬과 달리 필수로 두지 않았다. (사용자 결정, 2026-12-19)
- 결정일: 2026-12-19

### P3. 창은 layer-shell overlay, 키보드 독점

- 결정: 인증 창은 overlay 레이어의 layer-shell 표면으로, 네 변에 붙여 화면 전체를 덮고(배경은 반투명),
  키보드 상호작용은 `exclusive`로 한다. 출력은 지정하지 않아 컴포지터가 고른다(Pane은 가운데 출력).
  컴포지터는 `exclusive`를 지원하도록 고쳤다: top/overlay 레이어에 `exclusive` 표면이 떠 있으면
  `Server::focusSurface`, `View::focus`가 키보드 초점을 다른 표면으로 옮기지 않는다.
  표면의 매핑 상태는 `LayerSurface::mapped()`로 따로 들고 있어서, 그 표면의 unmap 처리 중에는 이미 해제된 것으로 본다.
- 이유: 다른 창 뒤에 숨거나 입력이 다른 창으로 새지 않게 한다. 이전 컴포지터는 `exclusive`를 `on_demand`와 똑같이 처리해서
  다른 곳을 누르면 초점이 빠졌다. (사용자 결정, 2026-12-19)
- 결정일: 2026-12-19

### P4. 인증 흐름은 polkit-kde-agent-1을 따른다

- 결정:
  - 한 번에 하나만 처리한다. 진행 중에 새 요청이 오면 오류로 끝낸다.
  - 신원(identity)이 여럿이면 목록에서 고른다. 로그인한 사용자가 목록에 있으면 그것을 기본으로 고른다.
  - 비밀번호가 틀리면 새 세션으로 다시 묻고, 3번 실패하면 끝낸다.
  - 취소(버튼, Esc, 컴포지터가 창을 닫음)나 polkitd의 취소는 세션을 취소하고 끝낸다.
- 이유: KDE 구현(`policykitlistener.cpp`)과 같은 사용자 경험. polkit-qt-1 소스상 `Session`은 completed 뒤 내부 세션을
  해제하므로 그 뒤 `cancel()`을 부르지 않게 상태(`sessionRunning_`)를 따로 둔다. `AsyncResult`는 라이브러리가 `new`로 넘겨주고
  지우지 않으므로 `setCompleted()` 뒤 직접 지운다.
- 결정일: 2026-12-19

## 확인하지 못한 것

- 이 개발 환경에는 polkitd와 logind 세션이 없어 실제 등록과 인증은 확인하지 못했다. 단위 테스트(요청 상태, 신원 이름)와
  QML 창 테스트만 돌렸다.
- 이 개발 환경에 wlroots가 없어 컴포지터 변경은 컴파일하지 못했다.

## 참고 문서

- polkit 에이전트 개념: https://www.freedesktop.org/software/polkit/docs/latest/polkit.8.html
- polkit-qt-1: https://api.kde.org/polkit-qt-1/html/
- wlr-layer-shell keyboard_interactivity: https://wayland.app/protocols/wlr-layer-shell-unstable-v1
