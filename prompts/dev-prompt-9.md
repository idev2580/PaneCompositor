# Development Prompt 9: 셸 앱 메뉴 버튼 클릭 시 크래시 원인 분석용 상세 로그

## User request (ko)

현재 빌드에서 셸 TopBar의 앱 메뉴(launcher) 버튼만 누르면 튕김.
뭐가 문제인지 원인 분석을 위해 로그를 자세히 찍도록 만들어달라는 요청.

## Symptom (사용자 제보, 미확인)

- `pane-shell` TopBar 좌측 `launcher_button` 클릭 → 크래시.
- 아직 미확인 사항:
  - 죽는 프로세스가 `pane-shell`인지 `pane-compositor`인지 (또는 둘 다).
  - 크래시 로그/코어덤프/터미널 출력 유무.
  - `control_button`(우측 퀵컨트롤)도 튕기는지, 런처만 튕기는지.
  - 최초 1회 클릭부터 튕기는지, show/hide 반복 후 튕기는지.

## Suspect path (코드 기준)

클릭 경로:

```
TopBar launcher_button signal_clicked
→ ShellApplication::toggleLauncher()
  → ControlPanel::visible()/hide()
  → LauncherPanel::toggle() → show() → window_->present() + search_->grab_focus()
→ (Wayland) 새 layer-surface map (OVERLAY, ON_DEMAND, margin-top 44)
→ compositor Server::handleNewLayerSurface()
→ LayerSurface::create/initialize/configure/handleMap
→ Server::arrangeLayers() + Server::focusSurface()
```

주요 용의점:

1. Shell: `LauncherPanel::show()`의 `present()` + `grab_focus()` 순서/상태.
   최초 show 시점에 윈도우/서피스가 아직 map 전일 수 있음.
2. Shell: `LauncherPanel::populateApplications()` 결과물(`entries_`,
   `Gio::AppInfo` 목록, ListBox 행)이 show 경로와 상호작용하는지.
   생성자는 성공(셸은 뜸)하므로 show/toggle 경로에 집중.
3. Compositor: OVERLAY + `ON_DEMAND` 패널의 최초 map →
   `arrangeLayers()`(usable 스레딩) + `focusSurface()`(keyboard enter)
   경로에서 null/상태 가정 위반.
4. Compositor/Shell 공통: `launcher-panel.blp`의 `default-height: 0`이
   최초 configure 사이즈 계산에 미치는 영향 (0 높이 configure).
5. Builder 소유권: `builder_` 장수명 + 소멸자 `delete window_` 패턴은
   종료 시점 이슈로 보이며 클릭 크래시와 직접 관련은 낮음. 참고용으로만 기록.

## What to implement

1. **상세 추적 로그 추가 (이번 턴의 본체)**
   - Shell (`pane-shell`, glib 로그):
     - `TopBar`: 버튼 clicked 진입.
     - `ShellApplication::toggleLauncher/toggleControlPanel`: 진입/종료,
       각 패널 visible 상태, 포인터 유효성.
     - `LauncherPanel/ControlPanel`: `toggle/show/hide/visible`,
       `window_` 주소, `get_visible()`, `present()` 전후,
       `grab_focus()` 전후, `populateApplications()` 앱 개수/행 개수.
   - Compositor (`pane-compositor`, `wlr_log`):
     - `Server::handleNewLayerSurface/arrangeLayers/focusSurface/focusNext`.
     - `LayerSurface::initialize/configure/handleCommit/handleMap/
       handleUnmap/handleDestroy`: namespace/layer/anchor/margin/
       exclusive/keyboard-interactive/mapped 여부, output 포인터.
   - 로그 레벨: 평소엔 조용히, `PANE_DEBUG=1` (또는 `G_MESSAGES_DEBUG`,
     `WLR_DEBUG`)일 때만 상세 추적이 나오도록 가드.
   - 민감정보 없음 (앱 이름 목록 전체 덤프는 개수만, 필요시 이름은 debug 한정).
2. **재현/채증 절차 문서화**
   - `gdb --args ./build/pane-compositor` 및 `./build/pane-shell` 단독 실행법,
     `WAYLAND_DISPLAY` 확인법, 코어덤프(`coredumpctl`) 확인법을 프롬프트 결과에 기록.
3. **원인 확정 후 최소 수정** (이번 턴에서는 로그까지만, 수정은 별도 승인)
   - 로그로 범인 함수/널 포인터/프로토콜 순서가 확정되면 그때 최소 패치 제안.

## Plan

1. `prompts/dev-prompt-9.md` 작성 (본 파일).
2. 사용자에게 질문:
   a. prompts 외 파일 수정 허가 (아래 대상 목록).
   b. 외부 로깅 라이브러리 사용 여부 (아래 검토 참조).
   c. 크래시 증상 보충 (어느 프로세스가 죽는지, 터미널 로그/코어덤프 유무,
      우측 버튼도 튕기는지).
3. 허가 후 구현:
   - Shell: 신규 `shell/include/pane/shell/Logger.hpp` +
     `shell/src/Logger.cpp` (가독성 관례: 객체별 파일 분리)에
     `PANE_DEBUG` 가드 추적 헬퍼 1종. 각 호출점에 1줄씩 추가.
   - Compositor: 기존 `wlr_log` 사용 유지, 신규 파일 없이 각 함수 진입점에
     `WLR_DEBUG` 1~2줄 추가. 필요시 `pane/Logger.hpp` 분리도 검토.
   - 빌드/테스트: `cmake --build build`, `ctest`, `-Wall -Wextra` 경고 0 유지.
4. 사용자에게 재현 명령어 전달 →
   로그/백트레이스 회수 → 다음 프롬프트에서 루트 cause 확정 및 패치.

## Files to touch (허가 필요)

- 신규: `shell/include/pane/shell/Logger.hpp`, `shell/src/Logger.cpp`
  (+ `shell/CMakeLists.txt`에 소스 1줄 추가).
- 수정 (로그 1~2줄씩만):
  - `shell/src/TopBar.cpp`, `shell/src/ShellApplication.cpp`,
    `shell/src/LauncherPanel.cpp`, `shell/src/ControlPanel.cpp`
  - `compositor/src/Server.cpp`, `compositor/src/LayerSurface.cpp`
- 수정 없음: `.blp`, 리소스, 배치/렌더 로직. 로그 외 동작 변경 금지.

## External library review (AGENTS.md 관례)

- 후보: `spdlog` (인기 C++ 로깅), `glog`, `fmt`.
- 판단: 이번 목적(크래시 구간 추적)은 기존 `wlr_log` + glib `g_debug`로
  충분하고, 새 의존성은 빌드/패키징(zypper) 부담만 늘림.
  → 권장: 신규 의존성 없이 기존 로그 인프라 + `PANE_DEBUG` 가드.
  → 질문으로 사용자에게 확인. 원하면 `spdlog` 도입안도 제시 가능.

## Constraints

- `AGENTS.md`: prompts 외 수정 전 허가. 로거는 별도 파일로 분리.
- 로그 추가 외 동작 변경 없음. `ctest` placement 통과 유지.
- 이번 턴은 원인 분석용 로그 + 재현 절차까지. 실제 크래시 패치는
  로그 확보 후 별도 프롬프트에서.

## Result

- 방향 전환 (사용자 지시): 과도한 로깅 + 클릭 불능 회귀 보고 →
  전량 원상복구(`git checkout` + Logger 신규 파일 삭제) 후
  `ShellApplication::toggleLauncher()` 진입/종료 2줄 프린트로 축소.
  컴포지터·TopBar·패널 파일은 원본 그대로.
- 사용자 재현 결과: 클릭 시 크래시는 유지, 셸 `enter` 프린트조차 안 찍힘 →
  크래시는 셸 핸들러 진입 이전. 앞단인 `Cursor::handleButton`
  진입/종료 2줄 프린트 추가 (`compositor/src/Cursor.cpp`만, +5줄).
- 코어 파밍 중단, 출력 모드 프린트 추가: `Output::initialize`에서
  preferred 모드(width/height/refresh) 1줄 출력.
- 사용자 로그: `no preferred mode` 확인 → 0Hz 광고 확정.
  수정: usable 모드 없으면 60Hz custom 모드 폴백 (test-first,
  거부되면 기존 동작 유지). `Output.cpp`만 수정.
- 사용자 로그: `custom mode ... rejected` → 폴백 미적용, 여전히 사망.
  수정2: 백엔드 모드 없을 때 광고 refresh 필드 직접 60Hz 고정 +
  `advertising` 1줄 출력.
- 사용자 로그: `advertising 60000` 찍혀도 동일 사망 → 포크 무용지물 확정.
  폴백+포크 전량 제거, `Output.cpp`는 모드 프린트만 유지. 다음 단계는
  WAYLAND_DEBUG 프로토콜 로그로 실제 광고값 + 클릭 구간 트래픽 확정.
- (아래는 폐기된 1차 시도 기록)
- 구현 완료 (2026-11-08): 아래 파일에 추적 로그 추가. 동작 변경 없음.
  - 신규: `shell/include/pane/shell/Logger.hpp`, `shell/src/Logger.cpp`
    (`PANE_DEBUG=1/true/yes/debug`일 때만 `g_log` 출력).
  - 셸 호출점: `TopBar.cpp`(버튼 clicked), `ShellApplication.cpp`
    (toggle 진입/종료 + visible 상태), `LauncherPanel.cpp`
    (toggle/show/hide/populate/filter/launch), `ControlPanel.cpp`
    (toggle/show/hide), `shell/CMakeLists.txt`(소스 1줄).
  - 컴포지터(`wlr_log(WLR_DEBUG)`, 이미 DEBUG 초기화됨): `Server.cpp`
    (`handleNewLayerSurface/arrangeLayers/focusSurface/focusNext`),
    `LayerSurface.cpp`
    (`initialize/configure-reparent/handleCommit/handleMap/
    handleUnmap/handleDestroy`).
- 검증: `cmake --build build` 경고/에러 0, `ctest` placement 통과.
- 런타임 재현: 이 실행 환경(샌드박스)은 `socket()` 생성 자체를 차단해서
  Wayland 소켓을 만들 수 없음 (`wl_display_add_socket_auto` 실패 확인).
  따라서 클릭-path 재현은 디스플레이가 있는 사용자 터미널에서 수행 필요.
- 사용자 확인 답변: 크래시 범위는 "전부 종료"(컴포지터까지 죽음) →
  컴포지터 map/arrange/focus 경로가 1순위 용의선. 다음 단계는 아래
  재현 명령의 로그 + 백트레이스 회수 후 원인 확정 및 최소 패치.

## Repro steps (사용자 터미널용)

```sh
PANE_DEBUG=1 ./build/pane-compositor 2>&1 | tee /tmp/pane-crash.log
# → 뜬 컴포지터 창에서 TopBar 좌측 앱 메뉴 버튼 클릭 → 크래시 시점까지 기록
```

백트레이스 채증 (둘 중 하나):

```sh
gdb --args ./build/pane-compositor
# (gdb) set env PANE_DEBUG=1
# (gdb) run  → 클릭 → 크래시 → (gdb) bt
```

```sh
coredumpctl list pane-compositor   # 크래시 후
coredumpctl info <pid>             # 백트레이스 확인
```

정상 클릭 시 예상 로그 순서 (어디서 끊기는지가 범인):

1. 셸: `TopBar: launcher_button clicked`
2. 셸: `ShellApplication::toggleLauncher: enter/toggling/exit`
3. 셸: `LauncherPanel::toggle/show: enter → presented → exit`
4. 컴포지터: `New layer surface: namespace=pane-launcher-panel ...`
5. 컴포지터: `LayerSurface::initialize: enter/exit`
6. 컴포지터: `arrangeLayers: enter/exit` (+ per-surface configure)
7. 컴포지터: `LayerSurface::handleMap → focusSurface: enter/exit`

유지보수 테스트: 이번 변경은 로그 전용(프로그램 로직 불변)이라
신규 테스트를 추가하지 않음. 기존 `ctest` placement 게이트 통과로 검증.
