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
