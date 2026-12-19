# 설계 문서: 트레이 아이콘 (요구사항 12번)

- 관련 요청: `prompts/dev-prompt-54.md` 12번, `prompts/prompt-20261220-051101-tray-icons.md`
- 관련 답: `docs/design/RequirementsPlan.md` 7절 답 2
- 브랜치: `qt-g-tray` 브랜치 (qt 브랜치에서 갈라짐). 끝나면 qt 브랜치에 합친다.
- 상태: 설계안. 사용자 확인 전 (2026-12-20)

## 사용자 요구 (원문)

- "12. 트레이 아이콘 지원할 것"
- 질문 "트레이 아이콘을 상단바 어디에 둘까요?"의 답: "QuickControl 바로 왼쪽에 붙어서. 세로모드면 그것도 작업표시줄마냥 버튼하나로 묶어야 해"

## 용어

- 트레이 아이콘: 앱이 상단 바에 올려 두는 작은 상태 아이콘 (예: 메신저, 클라우드 동기화, 원격 접속 프로그램).
- StatusNotifierItem (줄여서 SNI): KDE가 만든 트레이 아이콘 D-Bus 규약. 지금 Linux 앱의 트레이 아이콘은 대부분 이 규약으로 아이콘을 보낸다. Qt의 `QSystemTrayIcon`, KDE 앱의 `KStatusNotifierItem`, GTK 앱이 쓰는 libayatana-appindicator, Electron 앱이 모두 이 규약을 쓴다.
- StatusNotifierWatcher: 세션 버스 이름 `org.kde.StatusNotifierWatcher`, 객체 경로 `/StatusNotifierWatcher`. 앱이 자기 트레이 아이콘을 여기에 등록한다.
- StatusNotifierHost: 등록된 아이콘을 실제로 화면에 그리는 쪽. 여기서는 Pane 셸이다.
- DBusMenu (`com.canonical.dbusmenu`): 트레이 아이콘의 메뉴 내용(항목 이름, 아이콘, 체크 상태, 하위 메뉴)을 D-Bus로 넘기는 규약. SNI의 `Menu` 속성이 이 객체의 경로다.
- XEmbed 트레이: X11 시절의 옛 트레이 규약. Wayland에서는 직접 쓸 수 없고, XWayland 위에서 KDE의 `xembedsniproxy`가 SNI로 바꿔 준다.

## 화면 배치

가로모드 (작업표시줄이 앱별 아이콘으로 보일 때):

```
[Apps] [작업표시줄 아이콘들 ............] [시계] [알림 표시] [트레이1][트레이2][트레이3][빠른 제어 버튼]
```

- 트레이 아이콘 영역은 빠른 제어 버튼 바로 왼쪽에, 사이에 다른 것 없이 붙는다 (답 2).
- 트레이 아이콘이 없으면 영역의 폭은 0이다.
- 아이콘 한 칸: 폭 36px, 높이는 바 높이(44px) 전체, 그림은 22px (내 판단. Plasma 기본 아이콘 크기가 22px).
- 아이콘이 많아지면 트레이 영역은 줄어들지 않고 작업표시줄 쪽이 줄어든다. 작업표시줄은 이미 가로 스크롤이 된다 (내 판단).
- 다른 스레드(A 묶음)가 시계를 가운데로 옮기는 중이다. 트레이 영역은 시계 위치와 상관없이 빠른 제어 버튼 바로 왼쪽이다.

세로모드 (작업표시줄이 `ActiveApps (N)` 버튼 하나로 묶일 때):

```
[Apps] [ActiveApps (N)] ............ [알림 표시] [트레이 묶음 버튼][빠른 제어 버튼]
```

- 작업표시줄처럼 트레이 아이콘들을 버튼 하나로 묶는다 (답 2). 자세한 동작은 T5.

## 구조

```
앱 (QSystemTrayIcon, KStatusNotifierItem, libayatana-appindicator, Electron ...)
  ├─ RegisterStatusNotifierItem ─▶ pane-shell TrayWatcher
  │                                 (org.kde.StatusNotifierWatcher, /StatusNotifierWatcher)
  └─ 속성 읽기·시그널·Activate 등 ◀─ pane-shell TrayHost (org.kde.StatusNotifierHost-<pid>)
                                      ├─ TrayItem: 아이콘 하나. 속성을 읽고, New* 시그널이 오면 다시 읽고,
                                      │            Activate / SecondaryActivate / ContextMenu / Scroll 호출
                                      ├─ TrayIconProvider: 픽스맵(IconPixmap) → 이미지 (image://tray/...)
                                      ├─ 메뉴 읽기: DBusMenu → 셸 메뉴 (질문 1)
                                      └─ items (KeyedListModel, 키 = 서비스 이름+경로)
                                            └─▶ Main.qml ─▶ TopBar
                                                  ├─ 가로: TrayArea.qml (TrayIconButton.qml 여러 개)
                                                  └─ 세로: TrayGroupButton.qml ─▶ TrayPopup.qml
```

새 파일 (셸):

- `shell/src/TrayWatcher.cpp`, `include/pane/shell/TrayWatcher.hpp`
- `shell/src/TrayHost.cpp`, `include/pane/shell/TrayHost.hpp`
- `shell/src/TrayItem.cpp`, `include/pane/shell/TrayItem.hpp`
- `shell/src/TrayIconProvider.cpp`, `include/pane/shell/TrayIconProvider.hpp`
- `shell/src/TrayMenu.cpp`, `include/pane/shell/TrayMenu.hpp` (질문 1에서 직접 구현을 고를 때)
- `shell/ui/TrayArea.qml`, `TrayIconButton.qml`, `TrayGroupButton.qml`, `TrayPopup.qml`, `TrayMenu.qml`
- 테스트: `shell/tests/TrayWatcherTest.cpp`, `TrayIconProviderTest.cpp` 등

컴포지터와 설정 데몬은 바꾸지 않는다.

## 결정 기록

각 항목: 결정 / 이유 / 결정일. "내 판단"은 사용자가 정하지 않은 부분이다. 설계 확인 때 바꿀 수 있다.

### T1. 셸이 watcher와 host를 겸한다

- 결정:
  - 셸이 세션 버스 이름 `org.kde.StatusNotifierWatcher`를 가지고 `/StatusNotifierWatcher`에 watcher 객체를 둔다. 셸은 동시에 `org.kde.StatusNotifierHost-<pid>` 이름을 가지는 host다.
  - 이름을 이미 다른 프로그램(예: KDE의 kded)이 가지고 있으면 빼앗지 않고 host로만 붙는다. 그 프로그램이 이름을 놓으면 셸이 다시 가지려 한다.
  - 등록은 Plasma `statusnotifierwatcher.cpp`와 같이 처리한다. 인자가 `/`로 시작하면 보낸 쪽 버스 이름 + 그 경로, 아니면 그 버스 이름 + `/StatusNotifierItem`. 앱이 버스에서 사라지면 목록에서 지우고 `StatusNotifierItemUnregistered`를 보낸다.
  - `IsStatusNotifierHostRegistered`는 참, `ProtocolVersion`은 0 (Plasma와 같음).
- 이유:
  - Plasma에서는 kded의 statusnotifierwatcher 모듈이 watcher이고 plasmashell은 host만 한다. Pane 세션에는 kded가 없으므로 셸이 watcher도 맡는다. 알림 서버를 셸에 둔 것과 같은 방식이다 (`Notifications.md` N1).
  - freedesktop 명세 초안의 이름은 `org.freedesktop.StatusNotifierWatcher`이지만, 실제 앱은 `org.kde.*` 이름만 찾는다. Qt `qdbustrayicon.cpp`는 `org.kde.StatusNotifierWatcher`가 버스에 있을 때만 트레이가 있다고 본다.
- 결정일: 2026-12-20 (내 판단)

### T2. 아이콘 그림과 상태

- 결정 (Plasma `StatusNotifierItem.qml`과 같음):
  - `Status`가 `NeedsAttention`이면 `AttentionIconName` / `AttentionIconPixmap`을 먼저 쓰고, 없으면 일반 아이콘을 쓴다.
  - 일반 아이콘은 `IconName`이 있으면 이름(아이콘 테마)으로, 없으면 `IconPixmap`으로 그린다. 명세가 이름을 먼저 쓰라고 한다.
  - `IconThemePath`(KDE 확장 속성)가 있으면 그 경로에서도 아이콘 이름을 찾는다.
  - `IconPixmap`은 크기별 ARGB32(네트워크 바이트 순서) 이미지 목록이다. 셸의 이미지 제공자(`image://tray/...`)가 22px에 가장 가까운 것을 골라 그린다.
  - `OverlayIconName` / `OverlayIconPixmap`은 아이콘 오른쪽 아래에 겹쳐 그린다.
  - `AttentionMovieName`(움직이는 아이콘)은 쓰지 않는다. Plasma도 쓰지 않는다.
  - `NewIcon`, `NewAttentionIcon`, `NewOverlayIcon`, `NewTitle`, `NewToolTip`, `NewStatus` 시그널이 오면 해당 속성을 다시 읽는다.
- 순서: 등록된 순서대로 둔다 (내 판단. Plasma는 범주와 이름으로 정렬한다).
- 결정일: 2026-12-20

### T3. 누르기, 클릭, 휠

- 결정 (Plasma `StatusNotifierItem.qml`, `AbstractItem.qml`과 같음):
  - 터치 탭, 왼쪽 클릭: `Activate(x, y)`. `ItemIsMenu`가 참이면 대신 메뉴를 연다.
  - 길게 누르기, 오른쪽 클릭: 메뉴를 연다 (T4).
  - 가운데 클릭: `SecondaryActivate(x, y)`.
  - 휠: `Scroll(delta, "vertical")`, 가로 휠은 `Scroll(delta, "horizontal")`. 0이면 보내지 않는다 (Plasma 주석: 0을 받으면 깨지는 앱이 있다).
  - 마우스를 올리면 툴팁: `ToolTip`의 제목(없으면 `Title`)과 설명.
  - x, y는 아이콘 위치를 화면 좌표로 바꿔 넘긴다. 명세상 "창을 띄울 위치의 힌트"일 뿐이다.
- 결정일: 2026-12-20

### T4. 메뉴

- 결정:
  - `Menu` 경로가 있으면 셸이 그 DBusMenu를 읽어 셸의 메뉴로 띄운다. 항목을 누르면 앱에 `Event(id, "clicked", ...)`를 보낸다. 메뉴를 열기 전에 `AboutToShow`를 부르고, `LayoutUpdated` / `ItemsPropertiesUpdated`가 오면 다시 읽는다.
  - `Menu` 경로가 없으면 앱의 `ContextMenu(x, y)`를 불러 앱이 직접 메뉴를 띄우게 한다 (Plasma와 같음).
  - 메뉴를 읽는 방법은 질문 1.
- 결정일: 미정 (질문 1)

### T5. 세로모드 묶음 버튼

- 결정:
  - 세로모드에서는 트레이 아이콘들을 바에 늘어놓지 않고 버튼 하나로 묶는다 (답 2).
  - 버튼 아이콘: 바가 위에 있으면 아래 화살표, 아래에 있으면 위 화살표(펼친다는 뜻). 오른쪽 아래에 아이콘 개수를 작게 쓴다. 작업표시줄 아이콘의 창 개수 표시와 같은 방식이다 (내 판단).
  - 트레이 아이콘이 하나도 없으면 버튼을 숨긴다 (내 판단. 눌러도 빈 칸만 나온다).
  - 누르면 버튼 아래(바가 아래면 위)에 작은 팝업이 뜬다. 팝업 안에 트레이 아이콘을 한 줄에 4개씩 격자로 두고, 아이콘 아래에 이름(`Title`)을 쓴다 (내 판단. 세로 화면은 터치로 쓰는 경우가 많아 툴팁을 못 본다).
  - 팝업 안의 아이콘은 바 위에서와 똑같이 동작한다 (T3). `Activate` 하면 팝업을 닫는다. 메뉴는 팝업 위에 뜨고, 메뉴가 닫히면 팝업도 닫는다.
  - 팝업 바깥을 누르면 닫힌다.
- 결정일: 2026-12-20 (답 2, 세부는 내 판단)

### T6. `Passive` 상태 아이콘

- 결정: 미정 (질문 2)
- 참고: SNI의 `Status`가 `Passive`면 명세상 "숨겨도 되는" 아이콘이다. Plasma는 이것을 바에 두지 않고 펼침 화살표 뒤의 숨은 목록에 둔다.

### T7. XEmbed(옛 X11) 트레이 아이콘

- 결정: 미정 (질문 3)

### T8. 앱 창을 앞으로 가져오기

- 결정: 미정 (질문 4)
- 참고: Wayland에서는 앱이 자기 창을 마음대로 앞으로 올릴 수 없고 xdg-activation 토큰이 있어야 한다. Plasma는 `Activate` 직전에 토큰을 만들어 `ProvideXdgActivationToken`(KDE 확장 메서드)으로 넘긴다. Pane 컴포지터에는 xdg-activation이 아직 없다.

## 질문

1. (T4) 메뉴를 어떻게 읽을까요?
   - 가: 외부 라이브러리 libdbusmenu-lxqt를 쓴다. DBusMenu 읽기를 맡겨 코드가 줄지만, 결과물이 QtWidgets의 `QMenu`라 셸을 `QApplication`(QtWidgets)으로 바꿔야 하고, 메뉴 모양이 지금 작업표시줄 메뉴(QML `Menu`)와 달라진다. openSUSE 패키지가 있다.
   - 나: DBusMenu 읽기를 셸에 직접 구현하고 지금 작업표시줄과 같은 QML `Menu`로 띄운다. 코드는 늘지만 모양과 터치 동작이 다른 메뉴와 같다.
2. (T6) `Passive` 상태 아이콘을 어떻게 할까요?
   - 가: 상태와 상관없이 다 보인다.
   - 나: Plasma처럼 바에서는 숨기고, 펼침 버튼을 눌러야 보이게 한다 (가로모드에도 펼침 버튼이 생긴다).
3. (T7) 옛 X11 트레이 아이콘(XEmbed)도 이번에 지원할까요? XWayland(17번, K 묶음)가 먼저 있어야 하고, KDE의 `xembedsniproxy`를 띄워 SNI로 바꾸는 방식입니다.
4. (T8) 트레이 아이콘을 눌렀을 때 앱 창이 앞으로 오게 하려면 컴포지터에 xdg-activation 지원을 넣어야 합니다. 이번 작업에 같이 넣을까요?

## 참고 문서

- StatusNotifierItem 명세: https://specifications.freedesktop.org/status-notifier-item/0.1/status-notifier-item.html
- StatusNotifierWatcher 명세: https://specifications.freedesktop.org/status-notifier-item/0.1/status-notifier-watcher.html
- StatusNotifierHost 명세: https://specifications.freedesktop.org/status-notifier-item/0.1/status-notifier-host.html
- Plasma watcher: https://invent.kde.org/plasma/plasma-workspace/-/blob/master/statusnotifierwatcher/statusnotifierwatcher.cpp
- Plasma 시스템 트레이 host와 QML: https://invent.kde.org/plasma/plasma-workspace/-/tree/master/applets/systemtray
- DBusMenu 인터페이스: https://invent.kde.org/plasma/plasma-workspace/-/blob/master/libdbusmenuqt/com.canonical.dbusmenu.xml
- Qt 트레이 아이콘(앱 쪽): https://github.com/qt/qtbase/blob/6.8/src/gui/platform/unix/dbustray/qdbustrayicon.cpp
- libdbusmenu-lxqt: https://github.com/lxqt/libdbusmenu-lxqt, openSUSE 패키지 https://software.opensuse.org/package/libdbusmenu-lxqt
