# Development Prompt 7: 루트 CMakeLists.txt로 빌드 단순화

## User request (ko)

빌드를 편하게 하고 싶음. 루트에 `CMakeLists.txt`를 만들어야 하는지 질문.

## Current state

- 진입점이 둘로 분산: `cmake -S compositor -B build` (Shell 포함 빌드,
  `compositor/CMakeLists.txt`末尾의 `add_subdirectory(../shell)` 해킹에 의존),
  `cmake -S shell -B build-shell` (Shell 단독).
- `compositor/CMakeLists.txt`가 부모 디렉터리(`../shell`)를 끌어오는 구조는
  동작하지만 비표준이며, 진입점에 따라 `CMAKE_BINARY_DIR` 의미가 달라짐.

## What to implement

- 루트 `CMakeLists.txt` (슈퍼빌드) 추가:
  - `project(PaneCompositor)`, 옵션 `PANE_BUILD_COMPOSITOR=ON`,
    `PANE_BUILD_SHELL=ON`.
  - `add_subdirectory(compositor)`, `add_subdirectory(shell)`.
  - 단일 명령으로 전체 빌드: `cmake -S . -B build && cmake --build build`.
- `compositor/CMakeLists.txt`의 `add_subdirectory(../shell)` 해킹을
  "compositor가 최상위일 때만" 동작하도록 가드 (기존 `-S compositor`
  진입점 하위 호환 유지) 또는 제거 (루트 진입점으로 일원화).
  - 방안 A (권장): 가드 유지 — 두 진입점 모두 동작.
  - 방안 B: 제거 — 루트 진입점만 지원, 가장 단순.
- `Readme.md` Build 섹션을 루트 빌드 기준으로 갱신.
- 검증: 새로 configure + 빌드해서 `build/pane-compositor`,
  `build/pane-shell` 두 바이너리가 한 디렉터리에 생성되는지 확인.

## Decision

사용자 선택: 해킹 제거 (방안 B). 루트 진입점으로 일원화.

## Constraints

- `AGENTS.md`: prompts 외 수정 전 허가 (루트 CMakeLists 신규 생성,
  compositor/CMakeLists.txt 수정, Readme.md 수정 — 아래 질문으로 받음).
- 신규 의존성 없음 (빌드 시스템 정리만, 외부 라이브러리 불필요).
- 가독성: 각 서브 프로젝트 파일 분리 구조 유지, 루트는 오케스트레이션만.
