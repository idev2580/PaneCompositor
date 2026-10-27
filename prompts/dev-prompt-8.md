# Development Prompt 8: 새 창이 TopBar에 가려지지 않게 배치

## User request (ko)

Pane Shell에서 프로그램을 켜면 새 창이 무조건 0,0에 열려서 TopBar(셸 영역)에
가려짐. 셸 실행이든 외부 실행이든, 새 창이 셸에 안 가려지는 위치를 알아서
찾아서 열리도록 수정.

## Root cause (확정)

1. `View::handleMap`이 위치를 지정하지 않음 → 장면 트리가 기본값 (0,0)에
   놓임. 그래서 모든 새 창이 레이아웃 원점(= TopBar 영역)에 열림.
2. `LayerSurface::configure()`가 매번 `usableArea = fullArea`로 호출함.
   wlroots 문서상 `wlr_scene_layer_surface_v1_configure`는 usable_area를
   스레딩해서 exclusive_zone을 차감하도록 설계됐는데, 현재 코드는 표면마다
   독립 호출이라 TopBar의 exclusive zone(44px)이 어디에도 반영되지 않음.
   → 출력별 "사용 가능 영역" 개념 자체가 없음.

## Shell 측 사실 (변경 불필요)

- TopBar: TOP 레이어, TOP|LEFT|RIGHT 앵커, auto exclusive zone, 키보드 NONE.
- Launcher/ControlPanel: OVERLAY 레이어, 상하+좌/우 앵커, 상단 마진 44,
  exclusive 0 (영역 예약 없음), 키보드 ON_DEMAND.
- 패널들은 exclusive 0이라 배치 순서상 TopBar보다 먼저 두면 현재처럼
  TopBar 바로 아래에 위치함 (시각적 변화 없음).

## What to implement

1. **출력별 레이어 arrange + usable area 추적**
   - `Server::arrangeLayers(wlr_output*)`: 해당 출력의 레이어 표면을
     overlay→top→bottom→background 순으로
     `wlr_scene_layer_surface_v1_configure`에 usable_area 스레딩 호출.
     미매핑 표면은 스크래치 박스로 configure만 (sizing은 되되 영역은
     소비하지 않음 — 초기 configure가 map 전에 필요하기 때문).
   - `Output`에 usableArea 캐시 + `wlrOutput()` getter 추가.
   - `LayerSurface`에 mapped_ 플래그 추가, map/unmap/commit/destroy에서
     `server_.arrangeLayers(output)` 호출. `configure(full, usable)` 형태로
     변경. 트레이스 로그에 usable 영역 추가.
2. **새 창 캐스케이드 배치**
   - `View::handleMap`에서 `Server::placeView(view)` 호출.
   - 대상 출력 = 커서가 있는 출력 (없으면 중앙 출력).
   - `Placement.hpp/.cpp` (신규, 순수 함수):
     `initialViewPosition(usable, w, h, index)` — usable 원점에서 32px씩
     대각 캐스케이드, 영역 벗어나면 순환, 창이 영역보다 크면 원점에
     클램프. 장면 노드 위치 = 목표 − geometry 오프셋.
   - `Cursor`에 position() getter 추가, `Server`에 단조 배치 카운터.
3. **테스트** (`compositor/tests/test_placement.cpp`, 신규)
   - 프레임워크 없이 assert 기반, CTest 연결.
   - 핵심 회귀 케이스: 1280x720 + TopBar 44px → 첫 창이 (0,44)에 열림.
     캐스케이드 오프셋/순환/오버사이즈 클램프/빈 영역 케이스 포함.
4. `Readme.md` 마일스톤에 한 줄 추가 (선택).

## wlroots 역할 확인 (헤더 전수 grep)

- 출력 단위 usable-area 상태/API는 wlroots 0.20에 없음. `wlr_scene.h`의
  usable 언급은 `wlr_scene_layer_surface_v1_configure` 독스트링뿐
  (단일 표면 위치 계산 + 전달받은 박스 차감).
- xdg-toplevel 배치 API도 없음. `wlr_scene_xdg_surface_create`는 (0,0)에
  생성, `wlr_scene_node_set_position`으로 옮기는 것만 제공.
- 즉 wlroots는 정책 제외(policy-free) 라이브러리: 표면 단위 수학(앵커/
  마진/exclusive 계산)은 해주지만, 표면 간 순서 조율·출력별 usable 기억·
  새 창 배치 규칙은 전부 컴포지터 몫. wlroots 예제(tinywl)도 수동 배치.

## Non-goals (이번 턴 제외)

- maximize 시 usable 크기로 리사이즈 (인프라는 공유, 구현은 후속).
- 이동/리사이즈 중 usable 영역 구속.
- 기존 창의 재배치 (usable 변경 시 이미 열린 창은 안 움직임).

## Result

구현 완료. 루트 빌드 전체 컴파일 경고/에러 없음, `ctest` placement 통과,
단독 `-S compositor` 빌드에서도 테스트 통과. 런타임 육안 확인은 사용자
환경에서 필요 (이 환경은 디스플레이 없음).

## Constraints

- `AGENTS.md`: prompts 외 수정 전 허가. Placement는 별도 파일로 분리.
- 신규 의존성 없음 (wlroots 내장 API + 순수 연산, 테스트는 assert만).
