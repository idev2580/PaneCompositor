# 설계 문서: XWayland 지원 (요구사항 17번)

- 관련 요청: `prompts/dev-prompt-54.md` 17번 "XWayland 지원 필요",
  `prompts/prompt-20261220-051343-xwayland.md`
- 사용자 답 (RequirementsPlan 7절 6번): 배율이 걸린 화면에서 X11 앱을 키울지 묻자
  "설정 가능하게 두되, 안키우는게 기본"
- 브랜치: `qt-k-xwayland` 브랜치 (qt 브랜치에서 갈라짐, 마지막에 qt 브랜치에 합침)
- qt-integration에 구현을 통합했다. 아래의 초기 상태는 작업 시작 시점 기준이다.

## 1. 지금 상태

컴포지터는 Wayland 앱(xdg-shell 창)만 띄운다. X11 앱(Wayland를 모르는 앱)은 `DISPLAY`가 없어서
아예 실행되지 않는다. 창 관리 코드(`View`, `Cursor`, `Touch`, `ForeignToplevel`, `Server`)는
xdg-shell 창 객체(`wlr_xdg_toplevel`)를 직접 읽는다.

## 2. 쓰는 라이브러리

Xwayland 자체는 새 외부 라이브러리 없이 wlroots 0.20에 들어 있는 Xwayland 지원(`wlr/xwayland/xwayland.h`)을 쓴다.
wlroots 문서(헤더 주석)대로 이 지원은 세 부분이다:
Xwayland 프로세스 실행·감시, `xwayland_shell_v1` 프로토콜, X11 창 관리자(XWM).
컴포지터는 `DISPLAY`를 설정하고 `new_surface` 이벤트를 받아 창을 관리하면 된다.

빌드·실행에 필요한 것 (구현 전에 미니PC와 태블릿에서 설치 여부를 직접 확인한다):

- 미니PC(빌드): wlroots가 Xwayland 지원을 켜고 빌드됐는지, xcb 개발 헤더
  (`xcb/xcb.h`, `xcb/xcb_ewmh.h`, `xcb/xcb_icccm.h`: wlroots 헤더가 포함함),
  `wayland-scanner`와 `wayland-protocols`(아래 X4의 xdg-output 프로토콜 코드 생성용)
- 미니PC(빌드): X6 제목줄 글자용 cairo, pango 개발 패키지
- 태블릿(실행): `Xwayland` 실행 파일, cairo·pango 라이브러리
- 없는 패키지가 있으면 zypper 명령으로 정리해 드린다.

## 3. 구조

```
Server
 ├─ XwaylandManager      Xwayland 시작(지연 시작), DISPLAY 설정, 새 X11 창 분류
 │    ├─ XwaylandView        일반 X11 창 (창 관리 대상: 이동, 크기, 최대화, 최소화, 전체화면, 닫기, 작업표시줄)
 │    ├─ XwaylandUnmanaged   override-redirect 창 (메뉴, 툴팁: 창 관리 대상 아님, X11이 정한 위치에 그대로 표시)
 │    └─ XwaylandOutputs     Xwayland에게만 보내는 화면 크기·위치 정보 (배율 설정 구현, X4)
 └─ View                 창 하나. xdg 창과 X11 창이 같은 창 관리 코드를 타도록, 창 종류마다 다른 부분만 따로 구현
```

## 4. 결정 (확인받을 것)

각 항목: 결정 / 이유.

### X1. Xwayland는 X11 앱이 처음 접속할 때 시작한다 (지연 시작)

- 결정: `wlr_xwayland_create(display, compositor, lazy = true)`. 컴포지터는 시작할 때 X 소켓만 만들고
  `DISPLAY`를 설정한다. X11 앱이 처음 접속할 때 Xwayland 프로세스가 뜬다.
  `DISPLAY`는 셸을 실행하기 전에 설정하므로 셸에서 띄우는 앱은 모두 `DISPLAY`를 받는다.
- Xwayland를 시작하지 못하면(실행 파일 없음 등) 로그만 남기고 `DISPLAY` 없이 지금처럼 동작한다.
- 이유: X11 앱을 안 쓰는 동안 태블릿 메모리를 쓰지 않는다. wlroots가 지원하는 방식이다.
- 영향: `DISPLAY`가 생기면 일부 앱(예: X11을 먼저 고르는 Electron·Java·SDL 앱)이 X11로 뜰 수 있다.
  GTK는 이미 `GDK_BACKEND=wayland`로 고정돼 있어서 영향이 없다.

### X2. X11 창도 기존 창과 같은 창 관리 동작을 받는다

- 결정: 일반 X11 창(override-redirect가 아닌 창)은 `View`로 관리한다. 지금 xdg 창이 받는 동작을 그대로 받는다:
  - 처음 뜰 때 작업 영역 가운데 배치, 클릭·터치하면 초점과 맨 위로 올리기
  - 포인터와 터치로 이동·크기 조절 (앱이 `_NET_WM_MOVERESIZE`로 요청할 때. 기존 터치 판정 로직을 그대로 씀)
  - 최대화, 위로 끌어 최대화, 끌어서 최대화 풀기, 전체화면, 최소화, 닫기
  - 작업표시줄 목록(foreign-toplevel): 제목은 X11 창 제목, 앱 ID는 `WM_CLASS`의 class
  - `CenterWindow` D-Bus 동작
- 대화상자처럼 부모 창이 있는 창은 부모 창 가운데에 띄운다.
- 앱이 직접 위치·크기를 바꾸겠다고 요청하면(`request_configure`) 최대화·전체화면이 아닐 때만 받아들인다.
- 구현 방법: `Cursor`, `Touch`, `ForeignToplevel`, `Server`가 `wlr_xdg_toplevel`을 직접 읽는 곳을
  `View`의 함수(표면, 크기, 제목, 앱 ID, 크기 요청, 최대화 상태 알림, 닫기)로 바꾸고,
  이 함수들을 xdg 창용과 X11 창용으로 각각 구현한다.
- 주의: 창 조작 묶음 B(`qt-b-window` 브랜치)도 `View.cpp`, `Cursor.cpp`를 고친다. 나중에 qt 브랜치에 합칠 때
  충돌이 날 수 있어서, 이 작업에서는 위 함수로 바꾸는 것 외에 창 조작 동작 자체는 바꾸지 않는다.

### X3. override-redirect 창(메뉴, 툴팁)은 관리하지 않고 X11 위치에 그대로 그린다

- 결정: `override_redirect` 창은 창 관리 대상이 아니다. X11이 정한 위치에 그리고, 일반 창들보다 위,
  셸 상단바(top 레이어)보다 아래의 별도 장면 트리에 둔다. 키보드 초점은 wlroots가 제공하는 판정
  (`wlr_xwayland_surface_override_redirect_wants_focus`)이 참일 때만 준다.
- 이유: X11 규칙상 창 관리자는 override-redirect 창을 건드리지 않는다 (wlroots 문서 주석).

### X4. 배율: "X11 앱 키우기" 설정, 기본은 키우지 않음

사용자 답: "설정 가능하게 두되, 안키우는게 기본".

- 설정값 두 가지:
  - 키우지 않음 (기본): X11 앱 화면 픽셀 1개 = 실제 화면 픽셀 1개. 선명하지만 배율이 걸린 화면에서는 작게 보인다.
  - 키움: 화면 배율만큼 늘려 그린다. 크기는 Wayland 앱과 맞지만 흐릿하다.
- 동작 원리: Xwayland는 X11 화면 크기와 모니터 위치를 xdg-output 프로토콜의 "logical position/size"로 정한다
  (Xwayland 24.1 `hw/xwayland/xwayland-output.c` 확인: xdg-output이 있으면 wl_output의 픽셀 크기 대신 이 값을 씀.
  `-hidpi` 옵션은 rootful 모드 전용이라 쓸 수 없다).
  - 그래서 Xwayland 프로세스에게만 따로 xdg-output을 보내고(`XwaylandOutputs`), 거기에 원래 값 × 배수 k를 적는다.
  - 키우지 않음: k = 연결된 모니터 중 가장 큰 배율. 키움: k = 1 (wlroots 기본 동작과 같음).
  - X11 창의 X 좌표·크기 ÷ k = 화면 배치 좌표·크기. 창을 그릴 때 크기를 ÷ k로 지정하고
    (`wlr_scene_buffer_set_dest_size`), 포인터·터치 좌표는 × k 해서 앱에 보낸다
    (`wlr_scene_buffer.point_accepts_input`에서 변환).
  - 다른 Wayland 앱은 지금처럼 wlroots의 xdg-output을 받는다. 두 xdg-output이 섞이지 않게 wayland 전역 필터
    (`wl_display_set_global_filter`)로 Xwayland에게는 우리 것만, 나머지 앱에게는 wlroots 것만 보이게 한다.
    wlroots 문서가 권하는 대로 `xwayland_shell_v1`도 Xwayland에게만 보이게 한다.
- k를 "가장 큰 배율"로 정한 이유: X11에는 화면 전체에 배수가 하나뿐이다. 가장 큰 배율을 쓰면 어느 모니터에서도
  X11 앱이 늘어나지(흐려지지) 않는다. 대신 배율이 서로 다른 모니터를 같이 쓰면, 배율이 낮은 모니터에서 X11 앱이 더 작게 보인다.
  모니터가 하나면 이 차이는 없다.
- 설정을 바꾸거나 모니터 배율이 바뀌면 바로 적용한다: Xwayland에 새 값을 보내고, 열린 X11 창은 화면 배치 위치를 유지한 채
  X 크기를 다시 맞춘다. 앱 안의 글자 크기는 앱이 정하므로 바뀌지 않는다.
- 설정 경로 (탭투클릭과 같은 방식):
  - 설정 앱: 화면 설정 페이지에 "X11 앱 키우기" 항목 (KDE 화면 설정의 "레거시 앱(X11)" 항목과 같은 자리)
  - 설정 데몬: `display-settings.json`의 `"xwayland": { "scale_apps": false }`에 저장, 시작할 때 컴포지터에 적용
  - 컴포지터 D-Bus `org.pane.Compositor.Display`: `GetXwaylandScaleApps() → b`, `SetXwaylandScaleApps(b) → b`,
    시그널 `XwaylandScaleAppsChanged()`. 데몬 `org.pane.Settings.Display`도 같은 이름으로 둔다.

### X5. 커서, 클립보드, 작업 영역

- 커서: 포인터가 X11 창 위에 있으면 X11 앱이 정한 커서를 쓴다. X11 루트 창 커서는 기본 커서 이미지로
  설정한다(`wlr_xwayland_set_cursor`).
- 클립보드: `wlr_xwayland_set_seat`로 좌석을 연결하면 wlroots XWM이 X11과 Wayland 사이 클립보드를 옮긴다.
- 작업 영역: 상단바 등을 뺀 작업 영역을 X 좌표로 바꿔 `_NET_WORKAREA`로 알린다(`wlr_xwayland_set_workareas`).

### X6. 제목줄이 없는 X11 창 (사용자에게 따로 묻는 항목)

Wayland 앱과 GTK의 X11 앱은 제목줄을 직접 그리지만, 많은 X11 앱(Qt의 X11 모드, xterm, Java, Wine 등)은
창 관리자가 제목줄을 그려 주길 기대한다. 이 창을 터치로도 옮기고 닫을 수 있도록 컴포지터가 제목줄을 제공한다.

- 결정: 제목줄을 스스로 그리지 않는 X11 창(`_MOTIF_WM_HINTS`로 장식을 끄지 않은 창, 즉 wlroots의
  `decorations`가 `WLR_XWAYLAND_SURFACE_DECORATIONS_ALL`인 창)에는 컴포지터가 제목줄을 그린다.
  제목줄에는 끌기 영역과 최소화·최대화·닫기 아이콘 버튼을 둔다. 전체화면일 때는 그리지 않는다.
  (사용자 결정, 2026-12-20: "컴포지터가 제목줄을 그림")
- 제목줄에는 창 제목 글자도 넣는다. 글자는 cairo와 pango(pangocairo)로 그린다.
  (사용자 결정, 2026-12-20: "글자 넣음 (cairo·pango 사용)")
- 로컬 터치와 원격 입력(EIS, `NotifyTouch*`) 모두 같은 제목줄 처리를 사용한다.
  최소화·최대화·닫기 버튼 안에서 한 손가락을 **800ms 미만** 누르고 떼면 왼쪽 클릭을 한 번 실행한다.
  **800ms 이상**은 오른쪽 클릭이며, 세 버튼에는 오른쪽 클릭 동작이 없다.
  버튼을 벗어났다가 돌아오거나 시작점에서 10 논리 픽셀 이상 이동하면 취소한다.
  같은 좌석에 다른 접촉이 추가돼도 취소한다. 로컬과 원격을 함께 쓰는 경우도 포함한다.
  `wl_touch.cancel`은 앱에 전달한 모든 접촉을 취소하지만, 입력 장치나 EIS 송신기가
  한 ID만 취소하면 다른 손가락은 여전히 눌린 상태다. 남은 손가락을 떼거나 취소한
  직후부터 새로 시작하는 한 손가락 탭을 허용한다.
  제목줄 끌기 영역은 계속 창 이동에 사용하고 앱 본문에 시작한 터치는 앱에 전달한다.
  잠금·화면 꺼짐 시 진행 중인 접촉은 취소한다. 꺼진 화면을 켜는 터치는 버튼을 실행하지 않는다.
- 검사: `compositor/tests/TitlebarInput.cpp`는 버튼 경계와 취소 조건을 확인한다.
  `compositor/tests/TitlebarHandlers.sh`와 `TitlebarHandlers.cpp`는 별도 D-Bus 세션과
  headless 출력에서 Xwayland 창을 열어 wlroots 장치 이벤트와 `EisInputBridge` 입력의
  버튼 동작, 두 입력의 동시 사용, 창 이동, `wl_touch` 전달 및 화면 깨우기를 확인한다.
  실제 터치 장치나 원격 포털 연결을 요구하지 않는다.

## 5. 확인 방법

- 빌드는 미니PC에서 한다.
- 미니PC에서 headless(또는 중첩) 컴포지터로 X11 앱을 띄우고, 가상 포인터·터치 입력을 넣어 이동·최대화·닫기와
  배율 설정 두 가지를 직접 해 본 뒤 화면을 캡처해 보고에 첨부한다.
- 태블릿에는 미니PC의 결과물만 가져가서 실행한다.

## 6. 이번에 하지 않는 것

- X11 트레이 아이콘(XEmbed): 트레이 아이콘은 12번 설계(`qt-g-tray` 브랜치)에서 다룬다.
