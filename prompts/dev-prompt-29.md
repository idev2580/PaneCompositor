# 개발 요청 29: 설정 앱을 KDE/GNOME식으로 개편 (리스트+상세+반응형)

## 배경 (이 요구가 나온 이유)

- dev-prompt-27/28에서 만든 설정 앱은 카테고리 리스트와 내비게이션 없이 단일 화면으로 곧장 열리는 구조였다.
- 그 과정에서 설정 앱의 핵심 기능을 망가뜨렸다: 목록에서 설정 항목으로 진입하는 동작 자체가 존재하지 않아서("Display Settings 눌러도 아무것도 안 됨") 설정 앱으로서 동작하지 않고, 작은 해상도(640x480)에서는 좌우 분할이 쓸 수 없으며, 데몬이 떠 있지 않을 때 실행하면 막다른 화면에서 자동 복구도 안 된다.
- 아래 요구사항(KDE/GNOME식 리스트+상세, 반응형 전체화면 전환, 진입 동작 복구)은 이 파손을 고치기 위한 당연한 결론이다.

## 사용자 요구

- 설정 앱을 KDE 설정·GNOME 설정처럼: 왼쪽에 카테고리 리스트, 오른쪽에 설정 화면.
- 640x480에서도 설정 가능해야 함. 너비가 모자라면 스마트폰 설정앱처럼: 리스트에서 항목을 누르면 오른쪽만 바뀌는 게 아니라 화면 전체가 설정 화면으로 전환(리스트→전체화면→뒤로가기 반응형 내비게이션).
- 현 상태는 "Display Settings 눌러도 아무것도 안 됨" → 데몬 없이 뜨면 막다른 화면 + 재시도 무반응으로 보임. 데몬이 나중에 뜨면 자동 복구되도록.

## 구현할 내용

- QML 내비게이션 개편 (C++/D-Bus API 변경 없음):
  - `Main.qml`: `isNarrow`(너비 < 720) + `detailOpen` 불리언 내비게이션(비동기 StackView 대신 동기 전환). 데몬 없으면 `NoDaemonPage`, 있으면 `OverviewPage`.
  - 기존 `SettingsSidebar.qml`을 살려서 채택: 선택 signal(`selected(id)`) + id 기반 섹션 + 테스트용 objectName 추가. 기존 버튼은 내부 인덱스만 바꿔서 눌러도 아무 일도 안 생겼던 것이 이번 결함의 핵심.
  - `OverviewPage.qml`: wide면 Row(사이드바+상세 Loader), narrow면 사이드바 전체화면.
  - `DetailPage.qml`: narrow용 전체화면 상세(뒤로 헤더 + 카테고리 Loader).
  - `DisplayDetail.qml`: Display 전용 반응형 컨테이너. 상세 폭 기준 side-by-side(캔버스+폼) / stacked(캔버스 고정 높이+폼) 전환. 기존 `MonitorCanvas`/`MonitorForm`은 수정 없이 재사용.
  - 카테고리 등록: `Main.pageComponent(id)` 1곳. 추가 카테고리 = ListElement 1줄 + case 1줄.
- 최소 크기: 640x480에서 동작 보장(기본 960x640, narrow 임계 720).
- `DisplaySettingsClient`: `org.pane.Settings` NameOwnerChanged 감시 → 데몬 등장 시 자동 refresh(복구), 소멸 시 unavailable. Retry 유지.
- Shell `ControlPanel`의 `Open Settings` 비활성 버튼: 발사 경로 확인 후 가능하면 실제 기동 연결(하단 결정 참조).

## 테스트 계획

- 기존 `pane-settings-client-test` 유지(회귀).
- shell의 QuickTest 패턴을 미러한 내비게이션 테스트 추가 시도: narrow/wide 전환, push/pop, 뒤로가기. QML이 `displayClient` 컨텍스트 의존이라 C++ 스텁 필요. 시간 대비 입증이 안 되면 qmllint + offscreen 기동으로 대체하고 사유 기록.
- `qmllint`, 전체 `ctest`, offscreen 기동 스모크.

## 라이브러리 검토

- Qt Quick Controls의 StackView/ListView/ScrollView로 충분. 새 외부 라이브러리 불필요.

## 결정 필요 (구현 중 판단)

- Shell 버튼 연결: 보류. 요구는 설정 앱 자체였고 Shell 변경은 범위 밖이라 건드리지 않음.

## 구현 및 검증 결과

- `SettingsSidebar`(기존 파일 살림, 선택 signal 추가) + `OverviewPage`(wide SplitView / narrow 리스트·상세) + `DisplayDetail`(반응형) + `NoDaemonPage`로 개편. `DisplayPanel.qml` 삭제.
- "Display Settings 눌러도 무반응" 원인: 버튼이 내부 인덱스만 바꾸고 어디에도 연결 안 됨. `selected(id)` signal → 상세 페이지 연결로 해결.
- 사이드바 폭: SplitView preferred 220, 최소 160, 최대 320 + 드래그 조절 가능.
- `DisplaySettingsClient`가 데몬 NameOwnerChanged 감시 → 등장/소멸 시 자동 refresh.
- `Main`은 `displayClient`를 required prop으로 받음(shell 패턴, context property 제거).
- 테스트: `pane-settings-navigation` QuickTest(shell 패턴) — wide/none·선택, narrow 리스트·상세·뒤로·와이드 복귀, 데몬없음 화면 + PNG 4장 촬영. 전체 ctest 13개 통과, qmllint 에러 0.
- PNG 4장 픽셀 확인: wide-none(리스트+플레이스홀더), wide-display(리스트+캔버스+폼), narrow-none(전체 리스트), narrow-display(뒤로+스택형 상세) 전부 정상.
