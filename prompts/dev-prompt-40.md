# 개발 요청 40: Ctrl+Alt+F(N)으로 VT 전환

## 사용자 요청

- 컴포지터에서 Ctrl+Alt+F(N) 키를 눌러도 VT 전환이 안 된다. 가능하게 해 달라.

## 원인

- `Server`가 `wlr_backend_autocreate(eventLoop_, nullptr)`로 백엔드를 만들어
  `wlr_session`을 받지 않았고, 키보드 단축키 처리(`Keyboard::handleShortcut`)에도
  VT 전환 처리가 없었다. 그래서 Ctrl+Alt+F(N)은 그냥 클라이언트로 전달됐다.

## 구현 내용 (참고 문서)

- wlroots `<wlr/backend.h>` 문서: `wlr_backend_autocreate(loop, session_ptr)` —
  `session_ptr`이 non-NULL이면 백엔드와 함께 만들어진 세션으로 채워진다.
  → `Server::session_`에 받아 둔다 (중첩/헤드리스 백엔드면 NULL).
- wlroots `<wlr/backend/session.h>` 문서: 세션이 VT 상태를 관리하며
  `wlr_session_change_vt(session, vt)`로 전환한다.
  → `Server::changeVt(unsigned vt)` 추가. 세션이 없으면 false를 돌려 키를
  클라이언트로 넘긴다.
- xkeyboard-config의 `symbols/srvr_ctrl`(기본 키맵에 포함)은 Ctrl+Alt+F1..F12를
  `XF86_Switch_VT_1..12` 키심으로 만든다.
  → `Keyboard::handleShortcut`에서 `XKB_KEY_XF86Switch_VT_1..12`를 받으면
  `server_.changeVt(N)` 호출. 이 키심은 Ctrl+Alt 상태에서만 나오므로
  기존 Alt+F1(다음 창 포커스)과 겹치지 않는다.

## 변경 파일

- `compositor/include/pane/Wlroots.hpp` (`wlr/backend/session.h` include)
- `compositor/include/pane/Server.hpp` (`session_`, `changeVt`)
- `compositor/src/Server.cpp` (세션 받기, `changeVt` 구현)
- `compositor/src/Keyboard.cpp` (VT 키심 처리)

## 후속: 다른 VT로 넘어가면 컴포지터가 죽음

### 사용자 보고

- 다른 터미널로 바꾸고 돌아오니 죽는다. `connector DSI-1: De-allocating CRTC 152`,
  `Failed to disable CRTC 152` 직후 `GetOutputs failed: "The name is not activatable"`.

### 원인 (태블릿 coredump로 확인)

- SIGSEGV 스택: `wlr_addon_find` ← `wlr_output_layout_get` ← `wlr_output_layout_get_box`
  ← `pane::LayerSurface::configure()` (LayerSurface.cpp:73) ← `LayerSurface::handleCommit`.
- wlroots 0.20 DRM 백엔드는 세션이 비활성화될 때(VT 전환) 연결된 출력을 모두
  `wlr_output_destroy`한다 (`backend/drm/backend.c` `handle_session_active`).
  위 CRTC 로그 두 줄은 이때 나오는 정상 로그다.
- `wlr_layer_surface_v1->output`은 wlroots가 출력 파괴 시 정리해 주지 않는 원시 포인터인데,
  컴포지터도 출력 파괴를 듣지 않았다. 그 뒤 셸(사이드 패널)이 커밋하면
  `configure()`가 이미 파괴된 출력으로 `wlr_output_layout_get_box`를 호출해 죽었다.

### 수정

- layer-shell 프로토콜 `closed` 이벤트 설명("The output may have been destroyed ...
  The client should destroy the resource after receiving this event, and create a new
  surface if they so choose")과 wlroots `wlr_layer_surface_v1_destroy` 문서
  ("Notify the client that the surface has been closed and destroy the struct")에 따라,
  `LayerSurface`가 자기 출력의 destroy 신호를 듣고 출력이 사라지면
  `wlr_layer_surface_v1_destroy`로 표면을 닫는다.

### 검증

- 로컬에서 wlroots 0.20.2를 AddressSanitizer로 빌드하고 헤드리스 백엔드에서
  "출력 파괴 → 클라이언트가 layer surface 커밋"을 재현: 수정 전에는 태블릿과 같은 스택의
  heap-use-after-free, 수정 후에는 오류 없음.

### 변경 파일

- `compositor/include/pane/LayerSurface.hpp`, `compositor/src/LayerSurface.cpp`
