# 개발 요청 32: 화면 전환 시 작업 UI 닫기

## 사용자 요구

- 세로 모드에서 작업관리 메뉴(WindowList)를 열었든 닫았든, 가로 모드에서
  아이콘 우클릭 메뉴를 띄웠든 안 띄웠든, 화면이 전환(가로/세로)되면 그런
  작업 UI는 다 사라져야 한다. 그게 맞는 구현 방향이라는 의견.

## 현황 조사 (코드 기준, 테스트로 확정 예정)

- 우클릭 메뉴: 방향 전환 시 `barScreens.targets`가 바뀌어 바 전체가
  재생성되므로 델리게이트 안의 메뉴도 함께 파괴되어 사라진다.
  (명시적 close가 아니라 재생성의 부수 효과 — 테스트로 보증 필요)
- 작업 목록 패널: 바와 별도 윈도우(`shell.tasks`)라 전환 후에도 열린 채
  남는다. → 수정 필요.
- 런처/컨트롤 패널은 이번 요구 범위가 아니라 손대지 않는다.

## 구현 계획

1. `shell/ui/Main.qml`: `barScreens.targetsChanged`에 `tasks.hide()` 연결.
   방향 전환뿐 아니라 모니터 모드/화면 구성 변경 때도 목록이 닫히는 것이
   일관되게 맞다(사라진 화면의 팝업이 남지 않음).
2. `shell/tests/tst_shell.qml`에 전환 테스트 추가:
   세로에서 목록 열기 → 가로 전환 후 목록 닫힘 확인 →
   아이콘 우클릭 메뉴 열기 → 세로 전환 후 메뉴 소멸 확인.
3. `pane-shell-ui` + `pane-shell_qmllint`로 검증.

## 라이브러리 검토

- QML 5줄 내외 수정이라 신규 라이브러리 불필요.

## 변경 예정 파일 (사용자 승인 필요)

- `shell/ui/Main.qml`, `shell/tests/tst_shell.qml`.

## 구현 결과

- `Main.qml`에 `barScreens.targetsChanged → tasks.hide()` 연결 추가
  (QtObject는 기본 자식 속성이 없어 `Connections`를 프로퍼티로 선언).
- `test_orientationSwitchDismissesTaskUi` 추가: 수정 전 실패(목록이 남음),
  수정 후 통과. `pane-shell-ui` 전체 통과, qmllint 경고 0.
