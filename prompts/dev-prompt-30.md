# 개발 요청 30: 터치패드 탭투클릭(전역) + Inputs 설정 + 터치 회전보정 회귀 수정

## 사용자 요구

1. 터치패드 탭투클릭: 한 손가락 탭 = 좌클릭, 두 손가락 탭 = 우클릭.
   설정 앱에 "Inputs" 항목을 추가하고 해당 설정을 넣는다.
   장치별 설정이 아니라 전역(global) 설정으로 구현한다(추후 확장 여지 제외).
2. 터치스크린 화면 회전 추종 보정 코드(dce544b, TouchMapper + 커서 수준
   터치 신호) 투입 이후 터치 이상: 창을 잡고 드래그하면 이동이 아니라
   무조건 창이 늘어나고(리사이즈), 터치 클릭도 제대로 안 먹는다.
   원인을 확인해서 고친다.

## 구현 내용 (1: 탭투클릭)

- libinput 공식 문서(group__config) 확인: `tap_set_enabled(ENABLED)`의
  기본 매핑이 1/2/3핑거 = 좌/우/가운데라서 요구와 일치. 2핑거=우클릭
  보장을 위해 LRM 버튼맵도 명시 설정. `tap_get_finger_count() > 0`인
  기기에만 적용(일반 마우스 제외). 탭앤드래그 등 나머지 libinput
  설정은 건드리지 않음.
- 컴포지터: `InputManager`(전역 상태 + 장치 등장/변경 시 적용) +
  `org.pane.Compositor.Inputs`(Get/SetTapToClick + 신호). Display와
  서비스 이름이 다른 이유: sd-bus 연결 하나가 이름 하나만 소유해서
  `org.pane.Compositor`를 공유할 수 없음. 기본값 ON.
- 데몬: SettingsStore `inputs` 섹션(`tap_to_click`) + `InputClient` +
  `org.pane.Settings.Inputs`(`InputService`). 시작 시 저장값 적용.
- 설정 앱: 사이드바 "Inputs" + `InputsDetail`(탭투클릭 스위치) +
  `InputSettingsClient`. wide/narrow 내비게이션 연결.
- 신규 외부 라이브러리 없음(libinput·Qt Quick Controls 기존 사용).

## 조사 결과 (2: 터치 회귀)

- 문서(Drew DeVault "Input handling in wlroots", Wayland Book 터치 장)
  확인: 커서 집계 신호 → 표면-상대 좌표로 seat 전달이 정석. dce544b
  방향은 문서와 일치.
- 커밋 전후 비교 + 설치된 wlroots 0.20.2 실측 실험(합성 터치 장치로
  장치 신호와 커서 신호를 동시 관찰):
  - 매핑+NORMAL: 커서 좌표 == 장치 좌표, 레이아웃 (480,540) 정확.
  - 매핑+90도: 커서 좌표 사전 회전 (0.25,0.5)->(0.5,0.25),
    레이아웃 (540,480) 정확.
  - 미매핑+NORMAL: 동일하게 정확. 장치 식별 필터도 전부 통과.
  → Touch.cpp 좌표 경로는 전후 동일하게 정확. 이중 회전 없음.
  → 실험은 `TouchCursorSemanticsTest`로 커밋해 headless 회귀 차단.
- 확정 버그 1건 수정: `Daemon::applyStoredTouch()`가 저장된 터치 ID를
  기기 이름과 비교해서 수동 매핑이 재시작/핫플러그 때 절대 복원 안 됨.
  ID끼리 비교로 수정 + 순수 함수 `filterPresentTouch` 분리 +
  `TouchRestoreTest` 회귀테스트.
- Touch::handleDown(원시/레이아웃/표면 좌표) + TouchMapper::refresh
  (장치→출력 결정)에 WLR_DEBUG 로그 추가. 하드웨어 1회 실행이면
  매핑 상태와 착탄 좌표가 바로 드러남.
- 좌표가 맞아도 터치 드래그가 동작하지 않는 별개 결함 3종을 확정 패치:
  (a) move/resize 요청의 시트 검사가 포인터 포커스만 봐서 터치 요청이
  거부됨, (b) 그랩 앵커가 손가락이 아니라 오래된 커서 위치, (c) 터치
  이동이 그랩을 전진시키지 않아 창이 손가락을 안 따라감.
  패치: 터치다운 시리얼+클라이언트+좌표를 링에 기억하고, 요청의
  시리얼이 맞으면 터치 그랩으로 시작(커서를 손가락으로 워프 후 기존
  수학 그대로), 터치 이동/업/취소가 그랩을 전진/종료. 포인터 경로는
  호출값이 동일해서 동작 불변. 순수 링은 `TouchPressRingTest`로 검증.
- 시리얼 빗나감 폴백: 앱이 터치 시리얼이 아닌 낡은/합성 시리얼을
  인용하면 포인터 폴백으로 낡은 커서 앵커 점프 발생. 실시간 손가락
  위치 추적(`TouchPointTracker`, 테스트 포함) + 버튼 안 눌림 +
  단독 손가락이면 그 손가락에 그랩. 이제 단독 손가락 드래그는 항상
  손가락 기준 1:1.
- Qt 리사이즈 커서: SSD 아님(CSD, xdg-decoration 미제공). 최신 Qt가
  커서 모양에 쓰는 cursor-shape-v1을 구현 안 해서 모양 변경이 안 옴.
  `wlr_cursor_shape_manager_v1` + set_cursor 동일 규칙 적용으로 추가.
  요청 판정 로그 1줄만 유지(중복 무시 포함), 잡음 로그는 제거.
- 얇은 테마 대응: shape 이름이 테마에 없으면 적용이 묵살되므로
  문서화 이름 체인(`CursorShapeFallbacks`, 테스트 포함)으로 대체 탐색.
  테두리 너비 자체는 Qt(CSD 핸들) 소유라 컴포지터에서 못 넓힘.
- 상한 수동 매핑(모든 ID가 사망해서 자동 규칙까지 가리는 상태)을
  TouchMapper::refresh()에서 WLR_ERROR로 알림. 동명이기 터치스크린은
  콤보박스에 ID 꼬리표를 붙여 구분(잘못 고르기 방지) + 내비게이션 테스트.

## 테스트 계획
- 전체 ctest 16개 통과(기존 13 + 신규 3, store/내비게이션 확장 포함).
- `pane-settings_qmllint` 에러 0(경고 1건은 기존 코드).
- 설정 앱 offscreen 6초 기동 무에러. 컴포지터 headless 기동은
  샌드박스 소켓 차단으로 중단(10줄 소켓 프로브도 동일 실패, 환경 문제).
- 실하드웨어 확인 필요: 탭투클릭 실동작, 터치 드래그 이동/리사이즈.

## 라이브러리 검토

- 탭투클릭: 이미 링크된 libinput 직접 호출이 표준 방식. 신규 의존성 없음.
- 설정 UI: Qt Quick Controls로 충분. 신규 의존성 없음.
