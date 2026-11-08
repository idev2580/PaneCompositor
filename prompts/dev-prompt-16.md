# Development Prompt 16: Launcher 목록과 상단 영역 개선

## 사용자 요청 / What to implement

- All Apps의 앱 종류 선택을 드롭다운 대신 Chip 버튼으로 변경한다.
- LauncherTopArea에 Windows 8을 연상시키는 큰 시계와 날짜를 표시한다. TopBar 시계 크기는 유지한다.
- 로그아웃·절전·종료 등 세션 동작을 전원 버튼 메뉴에 모은다. 기존의 로그아웃/종료 확인창과 오류 처리는 유지한다.
- All Apps를 이름의 첫 글자 섹션으로 나눈다. 숫자·기호는 `#`, 영문은 대문자, 한글은 초성으로 분류한다 (`0AD` → `#`, `도움말 센터` → `ㄷ`).
- 앱 이름 아래에 desktop entry의 지역화된 설명을 표시한다. 설명이 없는 앱은 설명 행을 숨긴다.

## Plan

1. 기존 승인된 셸 UI·모델·테스트 변경 범위에서 진행한다. Qt Quick Controls의 ButtonGroup/Flow, Menu, ListView section과 기존 GIO desktop entry API를 사용한다. 추가 외부 라이브러리는 필요하지 않다.
2. 섹션 분류를 별도 C++ 파일로 분리하고, ApplicationModel에 description/section 역할과 섹션별 정렬을 추가한다.
3. 카테고리 Chip 영역, Launcher 전용 대형 시계, 전원 메뉴, 앱 목록 행을 별도 QML 컴포넌트로 구성한다. 즐겨찾기 상호작용은 재사용한다.
4. 모델 및 UI 테스트를 수정하고 한글·영문·숫자 섹션, 설명 표시, Chip 선택, 전원 메뉴와 확인창을 검증한다. 시스템 전원 동작은 실행하지 않는다.
5. 빌드·QML 정적 검사·CTest를 수행하고 가로/세로 화면 렌더링으로 배치를 확인한다.

## 구현 및 검증 결과

- CategoryChips.qml의 단일 선택 Chip으로 카테고리를 표시하며 좁은 화면에서는 줄바꿈한다.
- ApplicationSection.cpp에 이름 분류를 분리하고, ApplicationModel에 section/description 역할과 섹션별 정렬을 추가했다. GIO의 지역화된 description을 표시하고 검색에도 포함한다.
- AppListEntry.qml은 아이콘·이름·설명을 표시하며 즐겨찾기 우클릭/길게 누르기를 상속한다. ListView는 section 역할로 제목을 표시한다.
- LauncherClock.qml은 88px(좁은 화면 64px) 시간과 날짜를 별도로 표시한다. TopBar의 ClockWidget은 유지한다.
- PowerMenu.qml에 로그아웃·절전·종료를 모았다. 메뉴 닫힘 이후 로그아웃/종료 확인창을 열며, 확인창의 overlay 연결 문제도 수정했다.
- 빌드, QML 정적 검사, CTest 및 git diff --check를 수행했다.
- 모델 테스트는 숫자·기호·영문·한글 초성·쌍초성·분해 한글·악센트·이모지 분류, 섹션 연속 정렬 및 설명 검색을 확인했다.
- UI 테스트 17건은 기존 동작에 더해 Chip 선택, 섹션·설명 표시, 시계 크기, 전원 메뉴와 확인 취소를 검증했다.
- 임시 offscreen 렌더링으로 1200×900 및 420×900 화면 배치를 확인했다. 실제 세션 종료·절전·전원 종료는 실행하지 않았다.
