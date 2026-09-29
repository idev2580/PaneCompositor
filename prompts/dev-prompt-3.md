# Development Prompt 3: TopBar 리팩토링 (Blueprint 최대화·시계 분리)

## User request (ko)

셸부터 고친다. 요구사항:

- Blueprint에서 가능한 것은 최대한 Blueprint 안에서 해결하도록 리팩터링.
- TopBar가 화면 가로를 쭉 채우도록 수정.
- 시계를 별도 위젯(별도 컴포넌트)으로 완전 분리. `TopBarWidget` 혹은 `ShellWidget` 인터페이스로 묶는 장기 방향.
- Blueprint로 불가한 선언부는 코드에 두되, 선언부 시작·끝을 주석으로 반드시 표기.
- TopBar 위주로만 수정. LauncherPanel은 통째로 갈아엎을 예정이라 손대지 않음 (Placeholder 겸 앱 실행 테스트용).

## What to implement

- `shell/ui/top-bar.blp`: `CenterBox` 가로 확장 보장, 기존 `clock_label`을 빈 `clock_slot` 컨테이너로 교체.
- 신규 `shell/ui/clock-widget.blp`: 시계 `Gtk.Label` 선언 (플레이스홀더 텍스트·`pane-clock` 스타일).
- 신규 `shell/include/pane/shell/ShellWidget.hpp`: 장기 공용 위젯 인터페이스 (`widget()` 노출).
- 신규 `shell/include/pane/shell/ClockWidget.hpp`, `shell/src/ClockWidget.cpp`: `ShellWidget` 구현. 자체 Builder로 라벨 소유, 시계 포맷·갱신 주기는 명명 상수, 분 경계 맞춤은 이번 범위에서 제외하고 주석으로 기록.
- `shell/include/pane/shell/TopBar.hpp`, `shell/src/TopBar.cpp`: 시계 로직 제거, `ClockWidget` 소유·슬롯에 삽입. layer-shell 초기화 블록은 Blueprint로 표현 불가하므로 코드 유지 + 선언부 시작·끝 주석 표기.
- `shell/CMakeLists.txt` (`BLUEPRINT_NAMES`·소스·lint), `shell/resources/pane-shell.gresource.xml`에 `clock-widget` 등록.

## Implementation plan

1. `prompts/dev-prompt-3.md` 기록 (본 파일).
2. `AGENTS.md` 관례 따라 prompts 외 파일 변경 허가 + 인터페이스명(`ShellWidget` 권장 vs `TopBarWidget`) 확인.
3. 외부 라이브러리 검토: 시계 분리·풀너비는 gtkmm/`gtk4-layer-shell`/`blueprint-compiler` 기존 의존성으로 충분, 신규 도입 없음.
4. 위 파일 목록만 수정, LauncherPanel 일절 손대지 않음.
5. `blueprint-compiler lint` + `cmake --build` 로 검증.

## Constraints

- 인터페이스명 최종 선택은 사용자 확인 후 확정 (권장: `ShellWidget` — 패널 재사용까지 커버).
- 시계 분-경계 정확도 개선은 이번 범위 제외 (상수 분리 + TODO 주석만).
