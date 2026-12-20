# Firefox 렌더 버그와 Qt/GTK 제목줄 기본 높이 (묶음 C)

계획 문서: `docs/design/RequirementsPlan.md` 묶음 C. 원 요청: `prompts/dev-prompt-54.md`.
브랜치: qt-c-render-titlebar 브랜치 (qt 브랜치에는 합치지 않는다).

## 사용자 지시 (원문, 2026-12-19)

2. Firefox가 미친놈마냥 크게 렌더됨. 뭔가 잘못 건드린 듯. 근데 렌더랑 별개로 입력은 원래 위치로 되어서 지금 아예 입력과 출력이 따로놀음. 출력만 정신나감. (다른 GTK 앱들은 멀쩡)

20. Qt/GTK별로 앱들 제목 표시하는 줄 기본 높이 설정 기능 필요.(지금 Qt앱들이 너무 작아서 터치로 컨트롤이 안됨)

## 무엇을 구현하는가

- 2번: Firefox의 화면 출력 크기를 창 크기(입력 위치)와 맞춘다.
- 20번: Qt 앱과 GTK 앱의 제목줄 기본 높이를 각각 설정앱에서 정할 수 있게 한다.

## 구현 계획

### 2번 Firefox

- 원인: Firefox(widget/gtk `WaylandSurface.cpp`)는 내용 표면의 배율을
  `wl_surface.set_buffer_scale`이 아니라 `wp_viewporter`의 목적지 크기로 맞춘다.
  viewporter가 없으면 "Silently ignore missing viewport"로 그냥 넘어가므로,
  출력 배율이 1보다 크면 배율만큼 큰 버퍼가 그대로 1배로 그려진다.
  입력은 GTK 창(xdg toplevel) 크기 기준이라 원래 위치로 들어간다.
  다른 GTK 앱은 `set_buffer_scale`을 쓰므로 멀쩡하다.
  Pane 컴포지터는 `wp_viewporter`를 제공하지 않는다.
- 수정: 컴포지터에 `wlr_viewporter_create`로 `wp_viewporter`를 제공한다.
  wlr_scene은 표면의 viewport 상태를 그대로 반영한다.
- 확인: 미니PC에서 출력 배율 2로 중첩 실행한 Pane에 Firefox를 띄워
  수정 전후 캡처, 포인터 입력을 넣어 입력 위치와 출력이 맞는지 확인.

### 20번 제목줄 높이

- 현재: Pane은 xdg-decoration을 제공하지 않으므로 모든 앱이 제목줄을 직접 그린다(CSD).
  Qt는 QtWayland 장식 플러그인(bradient, adwaita)이 고정 높이로 그린다
  (adwaita 플러그인 `ceTitlebarHeight = 38`). GTK는 headerbar CSS로 높이가 정해진다.
- 방식은 사용자에게 묻는 중이다 (Qt: Pane 전용 장식 플러그인 / 컴포지터가 그리는 제목줄,
  GTK: Pane 세션에만 적용 / 사용자 gtk.css). 답이 오면 여기에 적는다.
- 설정값은 설정 데몬이 저장하고 설정앱에서 바꾼다(1번 지침: 모든 설정은 설정앱에서).
