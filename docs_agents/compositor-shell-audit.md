# Compositor 입력·Shell 기동과 Shell 선언성 점검 보고서

- 일자: 2026-09-29 (UTC)
- 범위: `compositor/{include,src}/*`, `shell/{ui,src,include,resources}/*`, `Readme.md`, `compositor/CMakeLists.txt`, `shell/CMakeLists.txt`
- 결론: 터치 입력은 현재 완전히 미지원이다. Shell 교체 방법은 있으나 문서·동작에 빈틈이 있다. Shell UI 뼈대는 Blueprint 선언이 잘 되어 있으나, 스케일 범위·초깃값·레이어셸 속성이 C++ 코드에 새어 있고, 함수 입출력 주석은 전무하다.

## 1. Compositor 입력과 Shell 기동

### 1.1 입력 경로 (포인터·키보드만 동작)

입력 진입점은 [Server.cpp](/home/server/projects/PaneCompositor/compositor/src/Server.cpp:322)의 `Server::handleNewInput`이다.

- `WLR_INPUT_DEVICE_KEYBOARD` → `Keyboard::create`
- `WLR_INPUT_DEVICE_POINTER` → `Pointer::create`
- 그 외 전부 `Ignoring unsupported input device` 로그 후 무시 (같은 파일 343–346행)

`Pointer`는 소멸 리스너만 갖고 실제 이벤트는 `Cursor`에 위임한다 ([Pointer.cpp](/home/server/projects/PaneCompositor/compositor/src/Pointer.cpp:13)). `Cursor`가 구독하는 신호는 motion / motion_absolute / button / axis / frame / request_set_cursor 뿐이다 ([Cursor.cpp](/home/server/projects/PaneCompositor/compositor/src/Cursor.cpp:34)). `seat` capability도 포인터+키보드만 설정한다 ([Server.cpp](/home/server/projects/PaneCompositor/compositor/src/Server.cpp:221)).

| 질문 | 답 | 근거 |
| --- | --- | --- |
| 터치 입력을 받을 수 있는가? | 아니오. 터치스크린 입력은 조용히 버려진다 | `touch`, `tablet`, `gesture` 문자열이 `compositor/`, `shell/`에 0건. `handleNewInput`의 else 분기가 터치·태블릿·스위치를 모두 무시 |
| `motion_absolute`가 터치인가? | 아니오. 절대좌표 포인터(드로잉 태블릿 퍽 이동 등)용이다 | 터치용 `wlr_seat_touch_notify_*`, `wlr_touch` 관련 코드 없음 |
| 키보드 단축키는? | `Alt+Escape` 종료, `Alt+F1` 포커스 순환 | [Keyboard.cpp](/home/server/projects/PaneCompositor/compositor/src/Keyboard.cpp:50) `handleShortcut`. 단, 하드코딩이며 설정 불가 |

문제점과 개선방향:

1. 문제: 터치·태블릿·스위치 미지원. 키오스크·태블릿·터치 노트북에서 Shell 버튼을 눌러도 반응이 없다. 개선: `WLR_INPUT_DEVICE_TOUCH` 분기를 추가하고, `wlr_cursor`의 터치 신호(`touch_up/down/motion/cancel`)를 `Cursor`에 연결한 뒤 `wlr_seat_touch_notify_*`로 전달한다. wlroots가 이미 제공하는 API이므로 신규 의존성은 불필요하다 (아래 §3 외부 라이브러리 검토 참조).
2. 문제: `updateSeatCapabilities`가 터치 capability를 절대 올리지 않는다. 개선: 터치 장치가 하나라도 있으면 `WL_SEAT_CAPABILITY_TOUCH`를 추가한다. GTK는 seat capability를 보고 터치 이벤트를 기대하므로 capability 누락은 클라이언트 측 터치 무력화로 이어진다.
3. 문제: 단축키·반복율·키맵이 하드코딩이다 (`xkb_keymap_new_from_names(context, nullptr, …)`, `wlr_keyboard_set_repeat_info(keyboard_, 25, 600)`). 개선: 키맵·반복율·단축키를 상수 또는 설정값으로 분리하고, 함수 주석에 명시한다. 당장 라이브러리를 새로 들일 단계는 아니다.

### 1.2 처음에 켤 프로그램 바꾸기

`ShellProcess::executable()` ([ShellProcess.cpp](/home/server/projects/PaneCompositor/compositor/src/ShellProcess.cpp:41))의 우선순위는 다음과 같다.

1. 환경변수 `PANE_SHELL_EXECUTABLE`이 비어 있지 않으면 그대로 사용.
2. 컴포지터 실행파일과 같은 디렉터리의 `pane-shell`에 실행권한이 있으면 사용 (`/proc/self/exe` + `readlink`).
3. 그 외에는 `PATH`에서 `pane-shell` 탐색 (`posix_spawnp`).

`Readme.md`에도 `PANE_SHELL_EXECUTABLE` 설명이 있다. 즉 "바꾸는 법" 자체는 존재한다.

문제점과 개선방향:

1. 문제: 빈 문자열(`PANE_SHELL_EXECUTABLE=""`)은 조용히 2단계로 폴백된다. 오타·빈 값과 "미설정"을 구분할 수 없다. 개선: 빈 값이면 경고를 로그하고 폴백함을 명시하거나, 빈 값을 오류로 처리한다.
2. 문제: 인자·환경·작업디렉터리·다중 클라이언트 지정이 불가하다. 지금은 단일 실행파일 경로 + 인자 없음(`arguments = {program, nullptr}`) 고정이다. 개선: 현 마일스톤에서는 env 단일 경로를 유지하되, 공백 포함 경로·인자 전달이 필요해지면 `PANE_SHELL_ARGV`-식 확장 또는 설정 파일 방식을 도입한다. 지금 당장 파서를 직접 만들지 말고, 필요해지면 `GKeyFile`/CLI 파서 같은 기존 라이브러리를 먼저 검토한다.
3. 문제: Shell이 비정상 종료하면 재시작하지 않는다. `handleChildSignal`은 `processId_ = -1`로 만들고 로그만 남긴다 (같은 파일 125–138행). TopBar 없이 컴포지터만 남는다. 개선: 정책(재시작 안 함 / 1회 / 항상)을 정하고, 재시작한다면 백오프+횟수 상한을 둔다. 무한 재시작 루프 방지책을 함께 넣는다.

### 1.3 Shell을 켜는 순서와 Shell 지원 범위

기동 순서는 [Server.cpp](/home/server/projects/PaneCompositor/compositor/src/Server.cpp:174) `Server::run`에 고정되어 있다.

1. `wl_display_add_socket_auto` 로 소켓 생성.
2. `wlr_backend_start` 로 백엔드 기동.
3. `WAYLAND_DISPLAY=<socket>`, `GDK_BACKEND=wayland` 를 `setenv` 로 주입.
4. `ShellProcess::start()` → `posix_spawnp` (SIGMASK 초기화 포함).
5. `WAYLAND_DISPLAY=…` 로그 후 `wl_display_run`.

Shell 지원은 layer-shell 프로토콜 전역(`wlr_layer_shell_v1_create(display_, 5)`)과 4개 레이어용 scene-tree(background/bottom/top/overlay) + `viewTree` 분리로 이루어진다. `layerTree()` 매핑은 [Server.cpp](/home/server/projects/PaneCompositor/compositor/src/Server.cpp:201)에 있으며, `LayerSurface`가 배치·재부모·configure·포커스를 담당한다 ([LayerSurface.cpp](/home/server/projects/PaneCompositor/compositor/src/LayerSurface.cpp:61)). 키보드 포커스는 `keyboard_interactive != NONE`일 때만 허용하고, Shell 측은 `gtk4-layer-shell` C API로 앵커·exclusive-zone·키보드모드를 설정한다 (TopBar=`TOP`+exclusive, 양 패널=`OVERLAY`+마진 44+`ON_DEMAND`).

문제점과 개선방향:

1. 문제: `ShellProcess::stop()`이 컴포지터 스레드에서 최대 약 2초간 블로킹한다 (`100 × 20ms` `nanosleep` 루프, [ShellProcess.cpp](/home/server/projects/PaneCompositor/compositor/src/ShellProcess.cpp:102)). 종료 경로(`~Server` → `stop`)가 느려지면 신호 종료가 지연된다. 개선: `SIGTERM` 후 무한 대기가 아니라 이벤트루프·타이머 기반 회수, 또는 짧은 그레이스 후 `SIGKILL`로 전환하는 현재 구조는 유지하되 대기 예산을 상수화하고 주석으로 명시한다. 블로킹 회수를 `wl_event_source` 타이머로 옮기는 것이 장기 해법이다.
2. 문제: Shell 시작 실패(`start()` false) 시 소켓·백엔드가 이미 떠 있는데 `run()`은 false만 반환한다. 실패 원인은 로그에 남지만 정리 순서가 암묵적이다. 개선: 실패 시 `wlr_backend_stop`/소켓 정리 의도를 주석 또는 코드로 명시한다.
3. 문제: `focusNext(nullptr)` 호출 규약이 암묵적이다. `LayerSurface::handleUnmap`은 `focusNext(nullptr)`로 "첫 번째 매핑 뷰"를 기대하는데, `nullptr`의 의미가 헤더에 문서화되어 있지 않다. 개선: `focusNext` 주석에 `nullptr = 처음부터 탐색`을 명시하거나 `focusFirst()`를 분리한다.
4. 문제: `View::handleRequestMinimize`라는 이름과 달리 최소화하지 않고 `suspended(false)`만 보낸다. 개선: 함수명을 `acknowledgeMinimize` 계열로 바꾸거나, 미지원 정책임을 주석에 명시하고 향후 최소화 정책 이슈와 연결한다.

## 2. Shell 선언성·분할·명명·주석

### 2.1 Blueprint 대비 코드 누수

뼈대(윈도우·박스·버튼·라벨·리스트 구조)는 3개 `.blp`에 선언되어 있고, C++는 `requireWidget` ([Builder.hpp](/home/server/projects/PaneCompositor/shell/include/pane/shell/Builder.hpp:10))으로 가져와 동작만 붙이는 구조라 방향은 맞다. 그러나 입력값·범위·초깃값이 코드에 새어 있다.

| 위치 | 코드에 있는 선언 | 있어야 할 곳 | 판단 |
| --- | --- | --- | --- |
| [ControlPanel.cpp](/home/server/projects/PaneCompositor/shell/src/ControlPanel.cpp:20) | `volume.set_range(0,100)`, `set_increments(1,10)`, `set_value(65)` | `control-panel.blp` (`Gtk.Scale` adjustment/속성) | 누수. Blueprint가 범위·증분·초깃값을 직접 표현할 수 있는데 코드가 덮어쓴다 |
| [ControlPanel.cpp](/home/server/projects/PaneCompositor/shell/src/ControlPanel.cpp:24) | `brightness` 동일 패턴, 초깃값 80 | `control-panel.blp` | 누수. 위와 동일 |
| [TopBar.cpp](/home/server/projects/PaneCompositor/shell/src/TopBar.cpp:28), [LauncherPanel.cpp](/home/server/projects/PaneCompositor/shell/src/LauncherPanel.cpp:31), [ControlPanel.cpp](/home/server/projects/PaneCompositor/shell/src/ControlPanel.cpp:29) | 레이어·앵커·마진·exclusive-zone·키보드모드 전량 | 중앙 헬퍼 또는 선언 인접 상수 | 부분 누수. `.blp` 문법으로 표현 불가하므로 코드에 있는 것 자체는 정당하나, 세 파일에 복사·붙여넣기되어 있다 |
| [LauncherPanel.cpp](/home/server/projects/PaneCompositor/shell/src/LauncherPanel.cpp:42) | `gtk_layer_set_margin(…, TOP, 44)` | TopBar 높이와 공유되는 상수 | 누수. `top-bar.blp`의 `default-height: 44`와 같은 값이 매직넘버로 중복된다 |
| [TopBar.cpp](/home/server/projects/PaneCompositor/shell/src/TopBar.cpp:44) | 시계 30초 갱신, 포맷 `"%a %H:%M"` | 상수 또는 설정 | 누수. 포맷·주기는 UI 정책이라 코드 깊숙이 있으면 안 된다. 30초 주기는 분 경계에서 최대 30초 늦게 바뀐다 |
| [LauncherPanel.cpp](/home/server/projects/PaneCompositor/shell/src/LauncherPanel.cpp:77) | 앱 행 위젯(버튼·박스·아이콘·라벨) 전체를 코드로 조립 | 동적 목록이므로 코드 생성은 불가피하나 행 템플릿은 `.blp` 조각으로 분리 가능 | 경계 사례. 당장 리팩토링 필수는 아니나 행 레이아웃 변경 시 `.cpp`를 열어야 한다 |
| 설정 버튼 비활성화 + 툴팁 | [ControlPanel.cpp](/home/server/projects/PaneCompositor/shell/src/ControlPanel.cpp:48) `set_sensitive(false)` + 미구현 문구 | `.blp`의 `sensitive: false` + 코드의 상태 연동 지점 | 경계 사례. 초기 비활성화 자체는 `.blp`에 두는 편이 선언적이다 |

개선방향:

1. `volume_scale`·`brightness_scale`의 범위·증분·초깃값을 `.blp`로 옮기고, `.cpp`의 `set_range/set_increments/set_value`를 삭제한다. 이후 settings-daemon 연동 시 코드가 담당할 것은 "값 읽기·쓰기 바인딩"뿐이어야 한다.
2. 레이어셸 초기화 3종(TopBar/Launcher/Control 공통: 네임스페이스·레이어·앵커·마진·exclusive·키보드모드)을 `shell/src/LayerShell.cpp` 같은 단일 헬퍼(예: `configureTopBar(window)`, `configureSidePanel(window, anchorEdge)`)로 모은다. `AGENTS.md`의 "객체별 파일 분리" 관례와도 맞는다.
3. `44`를 `TopBarHeight = 44` 같은 공용 상수로 분리하고, `.blp`의 `default-height`와 같은 출처를 공유함을 주석에 남긴다.
4. 시계 포맷·갱신 주기를 파일 상단 상수(`kClockFormat`, `kClockInterval`)로 빼고, 분 경계 맞춤(다음 분 00초에 1회 예약 후 매분 갱신)으로 바꾼다.
5. 런처 행은 당장 템플릿화하지 말고, 행 조립 함수(`makeApplicationRow`)로만 분리해도 충분하다. Blueprint 템플릿 도입은 행 디자인이 안정된 뒤에 검토한다.

### 2.2 분할·함수명·주석

분할: `Server/Cursor/Pointer/Keyboard/Output/View/LayerSurface/ShellProcess`, `ShellApplication/TopBar/LauncherPanel/ControlPanel/Builder`로 1클래스 1파일이 지켜지고 있다. `AGENTS.md`의 가독성 관례는 충족한다.

함수명: 대부분 동작이 드러나나(`toggle/hide/show/populateApplications/filterApplications/attach/beginInteractive/cancelInteractive`) 다음은 애매하다.

- `Server::run()` — 소켓+백엔드+env+Shell+이벤트루프를 한 번에 한다. `run`이라는 이름에 Shell 기동이 숨어 있다. `runAndStartShell`로 바꾸거나, Shell 기동을 별도 단계 호출로 분리하고 주석을 단다.
- `Server::focusNext(View*)` — `nullptr` 허용과 순환 탐색 의미가 이름에 없다.
- `Cursor::processMotion` — move/resize/hover+포커스 3역할을 한다. `updateHoverOrGrab` 계열로 분리하거나 역할을 주석에 명시한다.
- `Cursor::viewAt` — out-param 3개(`surface/sx/sy`) + 반환 `View*`라 시그니처만으로 계약 파악이 어렵다.
- `View::handleRequestMinimize` — 최소화를 수행하지 않는다(§1.3-4 참조).
- `TopBar::updateClock` — `bool` 반환이 `Glib::signal_timeout` 지속(true) 규약인데, 이름·주석에 드러나지 않는다.
- `ShellProcess::executable` — 정적 탐색기인데 인스턴스 메서드처럼 보인다. `resolveShellExecutable`이 의도를 더 드러낸다.

주석: 사용자 기준("이름으로 애매하면 한줄 주석으로 입출력·결과 설명")을 충족하지 못한다. 모든 `include/pane/**/*.hpp`, `shell/include/**/*.hpp`의 public 메서드에 입출력·결과 주석이 없다. 특히 out-param·소유권·스레드 가정이 위험하다. 예: `viewAt`의 포인터 유효범위, `LayerSurface::owns`의 root-surface 비교, `ShellProcess::stop`의 블로킹 예산, `TopBar` 소멸자의 `delete window_` (Builder 소유권 이전 가정).

개선방향:

1. 애매한 7개 함수에 한줄 계약 주석을 단다. 형식 예: `// 입력: …, 출력: …, 결과: …`.
2. `delete window_` 패턴(TopBar/Launcher/Control 소멸자)은 `Gtk::Builder`가 위젯 소유권을 호출자에게 넘긴다는 가정이므로, `Builder.hpp`에 소유권 주석을 추가한다. 장수명 `builder_`가 윈도우를 계속 참조하는데 윈도우만 `delete`하는 구조라 향후 dangling 위험이 있다. 대안으로 `Gtk::Builder::get_widget_derived` 기반 관리 또는 윈도우 포인터 소유권 명문화를 검토한다.
3. 매직넘버를 상수화한다: 커서 크기 `24`, 키보드 반복 `25/600`, TopBar 높이 `44`, 볼륨 `65`·밝기 `80`, 시계 `30s`, 종료대기 `100×20ms`. 상수 이름에 단위를 포함한다 (`kStopWaitAttempts`, `kStopWaitInterval` 등).

## 3. 외부 라이브러리 검토 (AGENTS.md 관례)

`AGENTS.md`는 "더 간단해지면 외부 인기 라이브러리를 찾고, 찾으면 사용 여부를 물을 것"을 요구한다. 이번 점검 범위에서 후보를 검토한 결과는 다음과 같으며, 도입 전 사용자 승인이 필요하다.

1. 터치 지원: 신규 라이브러리 불필요 (권장: Bresenham식 직접 구현이 아니라 wlroots 내장 `wlr_touch` + `wlr_seat_touch_notify_*` 사용). 이미 링크된 `wlroots-0.20`에 포함된 공식 API이므로 의존성 추가 없이 해결된다. 별도 제스처 라이브러리(`libinput` 직접 연동 등)는 현 단계에서 과하다.
2. 선언적 UI 확대: 신규 라이브러리 불필요. 이미 쓰는 `blueprint-compiler` + `Gtk::Builder` + (필요시) `Gtk::Builder::create_from_resource` + 템플릿으로 충분하다. QML류 도입은 프로젝트 방향과 어긋난다.
3. Shell 설정(기동 프로그램·단축키·시계 포맷): `GSettings/GKeyFile`이 후보이나, 현 마일스톤에서는 환경변수 + 코드 상수 정리로 충분하다. settings-daemon 마일스톤이 오면 그때 D-Bus/GSettings 바인딩을 검토한다. 승인 없이 의존성을 추가하지 않는다.

질문: (a) 터치 지원을 wlroots 내장 API로 직접 구현하는 방향으로 진행할까요? (b) settings-daemon 연동 전까지 `GSettings` 신규 의존성을 추가하지 않고 상수 정리로 마무리할까요?

## 4. 우선순위 정리

| 순위 | 항목 | 손댈 파일 |
| --- | --- | --- |
| P0 | 터치 입력 무시 수정 + touch seat capability | `compositor/src/Server.cpp`, `compositor/include/pane/Cursor.hpp`, `compositor/src/Cursor.cpp` |
| P0 | 스케일 범위·초깃값 `.blp` 이전 | `shell/ui/control-panel.blp`, `shell/src/ControlPanel.cpp` |
| P1 | 레이어셸 초기화 헬퍼로 중복 제거 + `44` 상수 공유 | `shell/src/*Panel.cpp`, `shell/src/TopBar.cpp`, 신규 `LayerShell.*` |
| P1 | Shell 비정상 종료 정책(로그만 vs 재시작) 결정 | `compositor/src/ShellProcess.cpp` |
| P1 | `stop()` 블로킹 예산 상수화·주석화 | `compositor/src/ShellProcess.cpp` |
| P2 | 애매한 함수 7종 한줄 계약 주석 + 매직넘버 상수화 | 전 헤더·해당 `.cpp` |
| P2 | `focusNext(nullptr)` 규약 명시, `handleRequestMinimize` 개명/주석 | `compositor/include/pane/Server.hpp`, `compositor/src/View.cpp` |
| P2 | 시계 분-경계 갱신 + 포맷 상수화 | `shell/src/TopBar.cpp` |
| P3 | 런처 행 조립 함수 분리 (템플릿화는 이후) | `shell/src/LauncherPanel.cpp` |
| P3 | `Builder` 소유권 주석 + 소멸자 `delete` 가정 명문화 | `shell/include/pane/shell/Builder.hpp` |
