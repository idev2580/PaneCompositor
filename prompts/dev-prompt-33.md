# 개발 요청 33: 데몬-독립 셸 설정 + 탭 좌우 분리 + 윈도우키 + 메뉴 패널 분리

## 사용자 요구

1. [해석 정정] 데몬 없이 셸 설정을 돌리라는 게 아니다. 정반대다.
   Settings Daemon은 컴포지터·셸 설정을 통합 관리하는 필수 인프라다.
   "데몬이 없어서 기본값으로 동작" 같은 폴백은 진짜 고장(데몬 미기동/
   크래시)을 가리는 설계이므로 없앤다. 셸 설정은 데몬에서 받아온다.
2. 터치패드 탭투클릭을 한 손가락(좌클릭 대체)과 두 손가락(우클릭 대체)
   설정으로 분리한다.
3. 윈도우(Super) 키로 런처가 켜지게 한다.
4. 아이콘 우클릭 메뉴가 44px 바 윈도우 안에 갇혀서 잘린다. 바 밖으로
   아래에 뜨도록 별도 레이어셸 패널로 분리한다.

## 조사 계획 (구현 전)

- #2: libinput 공식 문서에서 손가락 수별 탭 on/off 가능 여부 확인.
  불가능하면 정직하게 보고하고 대안(현행 유지/2핑거 액션 선택)을 묻는다.
  KDE 터치패드 설정 문서를 배경지식으로 먼저 본다(GNOME 금지).
- #3: `Keyboard.cpp` 단축키 패턴 확인 후 Super 단축키 + 컴포지터→셸
  시그널 방식 설계.
- #4: Qt Popup/메뉴는 윈도우 서피스 안에만 렌더되므로 별도 패널이 정답.
  `DismissArea`, `WindowList` 패널 패턴을 따른다.

## 구현 계획 (잠정)

1. [정정] 데몬 필수화 + 폴백 제거:
   - 컴포지터: 데몬 시작 실패 시 셸 실패처럼 fatal로 (현재는
     "Continuing without the Pane Settings Daemon" 찍고 계속 감 —
     조용한 고장의 근원). `PANE_NO_SETTINGS_DAEMON` 명시 opt-out만 예외.
   - 셸: 데몬 응답 없이 기본값으로 바를 띄우지 않는다. 설정 도착 전까지
     바 미생성 + 실패 시 loud 에러. 내가 #31에서 넣은 폴백 경로/테스트
     (defaults/fallback 케이스)를 걷어낸다.
   - 설정 앱의 NoDaemonPage는 정직한 표시라 유지.
2. 문서 확인 후 확정. 가능하면 데몬 store + D-Bus + 컴포지터
   `InputManager` + 설정 UI까지 분리. 불가능하면 보고 후 협의.
3. 컴포지터 Super 단축키 → D-Bus 시그널 → 셸 `Main.toggleLauncher()`.
   새 파일 분리(컴포지터 `ShellDbus`, 셸 `CompositorEvents`).
4. `IconMenuPanel.qml` 신규 레이어셸 패널(단일: 4개 액션, 그룹: 창 목록
   → 액션 2단계), 아이콘 위치 아래에 배치. 기존 인라인 메뉴 파일
   (`WindowActionMenu.qml`, `TaskbarGroupMenu.qml`)는 삭제. 테스트 전환.

## 라이브러리 검토

- 신규 의존성 없음. Qt Quick Controls + LayerShellQt + 기존 D-Bus로 해결.

## 사용자 결정 (2026-11-19)

- #1의 내 해석이 정반대였음(데몬-없는 폴백 제안). 사용자가 정정: 데몬은
  필수 중앙 인프라, 폴백이 아니라 필수화+폴백 제거가 요구사항.
- 정정안 승인 후 #1만 구현. #2는 단일 토글 유지(현행). #3·#4는 거부 유지.

## 변경 예정 파일 (사용자 승인 필요, #2는 문서 확인 후 확정)

- #1(구현됨): `compositor/src/Server.cpp`,
  `compositor/.../ChildProcess.{hpp,cpp}`,
  `shell/.../ShellSettings.{hpp,cpp}`, `shell/.../BarScreens.{hpp,cpp}`,
  `shell/tests/BarScreensTest.cpp`.
  결과: 데몬 기동 실패 fatal, 자식 비정상 사망 ERROR 로그(종료 시 제외),
  셸은 데몬 값 없이 바 미생성 + 10초 loud 타이머, 폴백 테스트를
  empty/no-targets 테스트로 교체. 전체 ctest 21개 통과, 경고 0.
- #1 후속(데몬 기동 검증): spawn 성공≠기동 성공. `Server::run()`이 데몬
  spawn 후 `org.pane.Settings` 이름 소유를 최대 5초 확인하고, 안 나타나면
  fatal. 신규 `BusWait.{hpp,cpp}` + `BusWaitTest`(부정 경로; 긍정 경로는
  실버스 필요). 자식 사망 로그에 exit 코드/시그널 포함. 전체 22개 통과.
- #1 후속2(stale 데몬 자동 정리): 크래시한 세션의 데몬이 버스 이름을 들고
  살아남으면 새 컴포지터가 좀비 데몬에 붙는 문제. 기동 시 이름 소유자가
  `pane-settings-daemon`이면 종료시키고 회수, spawn 후 이름 소유 +
  PID 일치까지 검증, 하나라도 실패하면 fatal. `BusWait`에
  ownerPid/executableMatches/terminateProcess/reclaimBusName 추가,
  `ChildProcess::processId()` 추가, 테스트는 환경 적응형(실버스 있으면
  긍정 경로까지). 전체 22개 통과, 경고 0. 동시 2인스턴스는 단일 플레인
  설계상 서로 뺏음(미지원).
- #1 후속3(대기 타임아웃 진단): 타임아웃 fatal 분기에서 데몬 pid를 동기
  reap해서 exit 코드/시그널/생존 여부를 바로 로그. (이벤트 루프 전이라
  SIGCHLD 핸들러가 못 하던 것.) 전체 22개 통과, 경고 0.
- 실기동 검증 결과: 컴포지터는 샌드박스 소켓 차단으로 Wayland 소켓 생성
  (`Server.cpp` "Failed to create a Wayland socket")에서 멈춤. 그 이상은
  실머신에서만 가능. 대신 데몬 단독 기동에서 실버그 발견: Qt가 에러를
  stderr가 아닌 곳으로 보내 데몬이 조용히 exit 1. 데몬·셸·설정앱 main에
  `QT_FORCE_STDERR_LOGGING=1` 강제. 데몬 스모크로 메시지 출력 확인.
  모의 버스 테스트로 BusWait 로직 전수 검증. 전체 23개 통과, 경고 0.
- 사용자 지시로 모의 테스트 전부 삭제 (`BusWaitMock.*` 3파일 + CMake 타깃).
  데몬 기동 로그 추가 (`main.cpp`, `CompositorClient.cpp`, `InputClient.cpp`,
  `Daemon.cpp`에 `Startup:`/`starting`/`ready` qInfo). 무버스 스모크로
  로그 출력 확인. ctest는 사용자 취소로 미실행.
- #3: `compositor/.../Keyboard.*`, `Server.*`, `DisplayDbus.*`, 신규
  `ShellDbus.*`, 셸 신규 `CompositorEvents.*`, `ShellApplication.cpp`.
- #4: 신규 `IconMenuPanel.qml`, `Taskbar.qml`, `TopBar.qml`, `Main.qml`,
  `LayerSurface.*`, `BarScreens.*`, `ShellApplication.cpp`, 셸 CMake,
  셸 테스트, 인라인 메뉴 2종 삭제.
