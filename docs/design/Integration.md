# PaneCompositor 통합 기록

2026-12-20 · 로컬 qt-integration · 기준 qt 7cd28de

[요구사항 계획](RequirementsPlan.md)의 A~F, H~K, N 구현 브랜치를 모두 병합했다. G·L·M은 설계 문서만 있어 이번 병합에서 제외했다. 원격 qt에는 반영하지 않았다.

## 구현 연결

- 창 배치(3·4·17)는 compositor/src/View.cpp에서 두 창의 짝, 분할 비율, 미리보기와 경계 조절을 처리한다. XdgView는 Wayland configure와 tiled 상태를, XwaylandView는 X11 프레임 크기와 위치를 적용한다. 이동하거나 최대화하면 짝을 해제한다.
- Firefox(2)는 Server::createProtocolGlobals에서 wp_viewporter를 제공한다. 클라이언트가 지정한 표면의 표시 크기를 반영한다.
- ShortcutActions.cpp에 기존 세 동작과 좌우 분할·최대화·잠금·전체 화면 캡처를 등록했다. 설정 앱에서 이 목록을 읽어 키를 바꾼다.
- PowerManager::setScreenOff에서 Server::screenOffChanged를 호출한다. ScreenOffLock이 설정된 지연 후 잠근다. 덮개로 내장 화면만 비활성화하는 별도 경로는 이 이벤트에 포함하지 않았다.
- Server::filterGlobal에서 잠금 및 캡처 프로토콜 접근 조건을 함께 적용한다. 잠금 진입 시 키 입력 수집을 취소하고, 잠금 중에는 새 수집·일반 단축키·D-Bus 캡처를 거부한다. X11 팝업도 잠금 중 숨긴다.
- 설정 앱의 메뉴, 페이지, 데몬 등록과 설정 저장을 통합했다. 셸의 Wi-Fi 입력창과 런처 오류 표시도 공통 색상을 사용한다.

## 확인 결과

CMake와 Ninja로 전체 빌드 후 CTest 42개가 통과했다. 격리된 세션 버스와 임시 홈, wlroots headless 출력에서 다음을 확인했다.

1. 단축키 목록에 8개 동작이 등록됐다. Ctrl+Win+←로 Wayland 설정 앱을 왼쪽에, Ctrl+Win+→로 X11 xterm을 오른쪽에 배치하고 Ctrl+Win+↑로 xterm을 최대화했다.
2. D-Bus 요청과 Print Screen으로 각각 PNG가 저장됐다. Win+L로 잠근 뒤 단축키 수집은 false를 반환했고 화면 캡처는 Session locked 오류를 반환했다.
3. 화면 꺼짐 후 1초 잠금을 설정했다. 꺼진 직후에는 잠기지 않았고 지연 후 잠겼으며 다시 켜도 잠금을 유지했다.

## 남은 검증과 개발

- 실제 태블릿의 연속 터치와 혼합 창 경계 조절, 배율별 Firefox 입력 위치, 전원 버튼·덮개·절전, 실제 PIN 및 비밀번호 해제를 확인한다.
- 격리 시험에서는 시스템 버스와 실제 오디오 서비스를 연결하지 않았다. Polkit 에이전트가 종료됐고 KWallet 초기화와 오디오 연결이 실패했다. 실제 세션에서 KDE 네트워크 재연결(9)과 함께 확인한다.
- 설정 앱의 빠른 설정 누락 항목(1), 제목줄 높이(20), 트레이(12), 입력기(19), 달력(21)은 후속 작업이다.
