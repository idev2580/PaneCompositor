# 디자인 개선: 컨트롤 패널, 설정 앱, 런처, 상단 바

## 사용자 요청 및 확정 사항

컴포지터(셸 + 설정 앱)를 디자인 위주로 다듬는다.

1. **컨트롤 패널 애니메이션 추가**: 오른쪽 가장자리에서 슬라이드 인/아웃 (`200ms`, `OutCubic`/`InCubic`, 런처와 동일한 타이밍 곡선).
2. **설정 앱 과도한 파란색 틴트 제거**: 설정 앱의 배경·표면·텍스트를 중립 무채색(다크/라이트)으로 변경하고, 파란색/보라색은 강조색(accent)에만 사용. 셸의 보라/파랑 틴트 테마는 유지.
3. **컨트롤 패널 Light 테마 미반영 수정**: `ControlPanel.qml`의 하드코딩된 배경(`#f0181a20`)과 구분선(`#66f5f6f7`)을 `Theme.panelBackground`, `Theme.border`로 교체해 Light/Dark 테마 전환이 즉시 반영되도록 수정.
4. **컨트롤 패널 스크롤 범위 통합**: 상단 제목 줄(`Quick Controls` + 설정 톱니바퀴)은 고정하고, 그 아래 퀵 컨트롤·슬라이더·구분선·알림 목록을 하나의 `ScrollView`로 통합(알림 목록 내부 스크롤 제거).
5. **런처 배경 투과**: 런처 본체 시트(~88% 불투명)와 종료 띠(~80% 어두운 반투명) 모두 배경이 은은하게 비쳐 보이도록 변경하고, 반투명 겹침(double-blending) 제거(Qt 6.8 개별 모서리 radius 및 겹침 없는 종료 띠 렌더링).
6. **런처 전원 버튼 개선**: `assets/icons/`에 Material Symbols SVG 아이콘(`power_settings_new.svg`, `restart_alt.svg`, `logout.svg`, `bedtime.svg`) 추가 및 `PowerMenu.qml` 적용, "Restart" 항목 추가 + 확인 다이얼로그 + `SessionController`의 `org.freedesktop.login1.Manager.Reboot` 연동.
7. **세로 모드 TopBar 시계/날짜 표기**: 세로 모드에서도 가로 모드와 동일하게 TopBar 중앙에 한 줄 `yyyy-MM-dd(ddd) HH:mm` 표시. 화면 폭이 매우 좁아 왼쪽 버튼(`Apps`, `Activity`)과 중앙 시계가 겹칠 때만 버튼 글자를 숨기고 아이콘(+창 개수)만 표시.

## 변경 파일 목록 (사용자 승인 완료)

- `assets/icons/PaneIcons.cmake`, `assets/icons/power_settings_new.svg`, `assets/icons/restart_alt.svg`, `assets/icons/logout.svg`, `assets/icons/bedtime.svg`
- `shell/CMakeLists.txt`
- `shell/src/ShellApplication.cpp`
- `shell/src/SessionController.cpp`
- `shell/ui/Theme.qml`
- `shell/ui/Main.qml`
- `shell/ui/ControlPanel.qml`
- `shell/ui/ControlPanelReveal.qml` (신규)
- `shell/ui/NotificationList.qml`
- `shell/ui/LauncherPanel.qml`
- `shell/ui/LauncherExitZone.qml`
- `shell/ui/PowerMenu.qml`
- `shell/ui/LauncherHeader.qml`
- `shell/ui/TopBar.qml`
- `shell/ui/Taskbar.qml`
- `shell/tests/tst_shell.qml`
- `settings-application/ui/Main.qml`
- `settings-application/tests/tst_navigation.qml`
