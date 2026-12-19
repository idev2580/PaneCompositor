# 설계 문서: 시계 팝업과 달력 연동 (요구사항 21번)

- 관련 요청: `prompts/dev-prompt-54.md` 21번, `prompts/prompt-20261220-051141-clock-calendar.md`
- 브랜치: `qt-m-calendar` 브랜치 (qt 브랜치에서 갈라짐)
- 관련: 11번(시계 중앙), 22번(시간 형식)은 `qt-a-panel-bar` 브랜치가 맡는다. 이 문서는 시계의 위치와 상단 바 표시 형식을 바꾸지 않는다.
- 상태: 사용자 확인 전 (초안)

## 원문

> 21. 시계 클릭 시 팝업 뜨면서 왼쪽이 시간 띄워주고 오늘 일정 표기, 오른쪽이 달력이 나오도록 구현. 달력은 Google calendar 염결이 되면 좋겠고, 기존에 KDE 앱 중에서 있으면 그거랑 연결할 수 있으면 좋겠음(미설치시 그냥 연동이 안되는 걸로)

질문 9 "Google Calendar는 KDE 앱을 거쳐서 연결할까요, Google 계정으로 직접 연결할까요?" 답: "KDE"

## 구조

```
KDE 캘린더 앱 (Merkuro 또는 KOrganizer)
  └─ Google 계정 추가 → Akonadi (KDE의 일정·연락처 저장 서비스)
                          └─ kdepim-addons의 "Calendar Events" 플러그인
                             (plasmacalendarplugins/pimevents.so, Plasma 시계 위젯이 쓰는 것과 같은 것)
                                └─(있으면 실행 중에 불러옴)─▶ pane-shell CalendarEventsSource
                                                               └─ 오늘 일정 ─▶ ClockPopup.qml 왼쪽
pane-settings "Calendar" 페이지 ─ 보여 줄 캘린더 선택 ─▶ ~/.config/pane-shellrc [PIMEventsPlugin] calendars
```

## 결정 기록 (초안)

### C1. KDE 일정은 Plasma 시계가 쓰는 캘린더 플러그인으로 가져온다

- 결정: 셸이 KDE Frameworks의 `CalendarEvents` 인터페이스(kdeclarative 안의 KF6CalendarEvents 라이브러리, `CalendarEvents::CalendarEventsPlugin`)로 `plasmacalendarplugins` 폴더의 `pimevents` 플러그인을 실행 중에 불러온다. 이 플러그인은 kdepim-addons 패키지에 들어 있고, Akonadi에 등록된 캘린더(Google 캘린더 포함)의 일정을 준다.
- Google Calendar 연결: KDE 캘린더 앱(Merkuro 또는 KOrganizer)에서 Google 계정을 추가하면 Akonadi의 Google 리소스(kdepim-runtime 패키지)가 일정을 받아 오고, 셸은 플러그인을 거쳐 그것을 읽는다. 셸이 Google 계정에 직접 붙지 않는다(답 9).
- 미설치 시: 플러그인 파일이 없으면 불러오지 않고 일정 목록만 비운다. 팝업의 시간과 달력은 그대로 동작한다(원문 "미설치시 그냥 연동이 안되는 걸로").
- 이유:
  - Plasma 시계 위젯(plasma-workspace `components/calendar/eventpluginsmanager.cpp`)이 `KPluginMetaData::findPlugins("plasmacalendarplugins")`와 `QPluginLoader`로 똑같이 불러온다. KDE 앱과 이어지는 KDE의 정식 경로다.
  - 셸이 Akonadi 라이브러리(KPim6)에 직접 링크하면 kdepim이 없는 기기에서 셸 자체가 실행되지 않는다. 플러그인을 실행 중에 불러오면 없을 때 연동만 빠진다.
- 새 빌드 의존성(셸): `KF6CalendarEvents`(kdeclarative), `KF6ConfigCore`(설정 다시 읽기, C3). 둘 다 KDE Frameworks다.

### C2. 팝업 모양

- 상단 바 시계(`ClockWidget.qml`)를 누르면 팝업이 열리고 다시 누르면 닫힌다. Esc로도 닫힌다(기존 `PanelWindow`와 같음).
- 다른 패널(Apps, Quick Controls, 창 목록)을 열면 닫히고, 팝업을 열면 다른 패널이 닫힌다(기존 `Main.qml`의 toggle 방식과 같음).
- 바깥을 누르면 닫히는 동작은 8번 버그(컨트롤 패널이 바깥 클릭으로 안 닫힘)를 고치는 `qt-a-panel-bar` 브랜치와 같은 방식으로 맞춘다.
- 위치: 상단 바 바로 아래(바가 아래쪽이면 바로 위), 가로 가운데. 11번으로 시계가 가운데로 가므로 시계 아래에 놓인다. 레이어 셸 역할 `Calendar`를 새로 두고, 기존 창 목록(`Tasks`)처럼 바 쪽 가장자리에만 붙인다.
- 왼쪽 (원문 "왼쪽이 시간 띄워주고 오늘 일정 표기"):
  - 큰 글씨 시간 `HH:mm`
  - 그 아래 날짜. 형식은 22번 `YYYY-MM-DD(Day)`를 따른다.
  - "오늘 일정" 제목 아래 오늘 일정 목록: 시작–끝 시간(종일 일정은 "종일"), 제목, 캘린더 색 막대.
  - 일정이 없으면 "오늘 일정 없음", 플러그인이 없으면 "KDE 캘린더가 설치되지 않음"을 보인다.
- 오른쪽 (원문 "오른쪽이 달력"): 이번 달 달력. 오늘 날짜를 강조색으로 표시한다. 요일 머리줄과 주(週) 단위 칸은 Qt Quick의 `MonthGrid`, `DayOfWeekRow`(Qt 문서의 Qt Quick Controls 달력 타입)를 쓴다.
- 날짜가 자정을 넘기면 "오늘"을 다시 계산해서 왼쪽 일정과 달력 강조를 바꾼다.

### C3. 보여 줄 캘린더 선택은 설정앱에서

- 사실: pimevents 플러그인은 설정 파일의 `[PIMEventsPlugin] calendars`(Akonadi 캘린더 번호 목록)에 적힌 캘린더만 보여 준다. 이 값이 비어 있으면 아무 일정도 나오지 않는다. 파일은 플러그인을 불러온 프로그램의 기본 설정 파일(`KSharedConfig::openConfig()`)이므로 셸에서는 `~/.config/pane-shellrc`다.
- 결정: 설정앱에 "Calendar" 항목을 새로 두고, kdepim-addons가 함께 설치하는 QML 모듈 `org.kde.CalendarEventsPlugin`의 캘린더 선택 화면(`PimEventsConfig`, Plasma 시계 설정의 "Calendar Events" 화면과 같은 것)을 그 안에 띄운다. 설정앱은 `KConfig::setMainConfigName("pane-shellrc")`로 셸과 같은 파일에 쓴다.
  - 모듈이 없으면 "KDE 캘린더가 설치되지 않음"과 필요한 패키지를 보인다.
- 셸은 `pane-shellrc`가 바뀌면 설정을 다시 읽고(`KSharedConfig::reparseConfiguration`) 플러그인을 다시 만든다.
- 이유: 작업 시 지침 1번 "설정앱에서 모든 설정을 다룰 수 있어야 함". 캘린더 목록을 얻으려면 Akonadi가 필요한데, 플러그인 쪽 화면을 쓰면 우리 프로그램이 Akonadi에 링크하지 않아도 된다.

## 필요한 패키지 (openSUSE 이름)

빌드할 때 (미니PC):

- kf6-kdeclarative-devel: `KF6CalendarEvents` (C1)
- kf6-kconfig-devel: `KF6ConfigCore` (C3)

일정 연동을 쓸 때 (실행하는 기기):

- kdepim-addons: `pimevents` 플러그인 (`/usr/lib64/qt6/plugins/plasmacalendarplugins/pimevents.so`)
- kdepim-addons-imports: 캘린더 선택 화면 QML 모듈 `org.kde.CalendarEventsPlugin` (C3)
- kf6-kirigami-addons, kf6-kitemmodels: 캘린더 선택 화면이 쓰는 QML 모듈
- kdepim-runtime: Akonadi Google 리소스
- akonadi
- KOrganizer 또는 Merkuro: Google 계정을 추가하는 KDE 앱

2026-12-20 미니PC 확인: kdepim-addons, kdepim-runtime, akonadi, akonadi-calendar, korganizer는 설치돼 있다. kf6-kdeclarative-devel, kf6-kconfig-devel, kdepim-addons-imports, kf6-kirigami-addons, kf6-kitemmodels는 없다.

## 원문에 없어서 넣지 않는 것

- 셸 안에서 일정 만들기·고치기
- 공휴일 표시, 음력 등 다른 Plasma 캘린더 플러그인
- 상단 바 시계 위치와 형식 변경 (`qt-a-panel-bar` 브랜치)

## 사용자에게 여쭤볼 것

- Q1. 오른쪽 달력에서 다른 날짜를 누르면 왼쪽 일정을 그 날짜 것으로 바꿀까요, 왼쪽은 항상 오늘만 보일까요?
- Q2. 달력에서 일정이 있는 날짜에 표시(점)를 할까요?
- Q3. 달력에 이전 달·다음 달로 넘기는 버튼(아이콘)을 둘까요?
- Q4. 일정을 누르면 KDE 앱에서 그 일정을 열까요? (pimevents 플러그인은 이 기능을 제공하지 않아서, 하려면 Merkuro/KOrganizer를 따로 실행해야 한다.)
- Q5. 셸에 KF6CalendarEvents, KF6ConfigCore 라이브러리를 새로 써도 될까요? (AGENTS.md: 외부 라이브러리는 쓰기 전에 묻는다)
