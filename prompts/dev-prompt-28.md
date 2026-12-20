# 개발 요청 28: 화면 설정 결함 3건 수정 (모드 조회·수동 회전·자동회전 방향)

## 보고된 결함

1. 사용 가능한 해상도·주사율을 설정 앱에서 얻어 쓸 수 없다. 모드 목록을 보고하지 않는 백엔드(headless 등)에서는 `GetModes`가 빈 배열을 돌려 콤보박스가 비어 있다. 하드코딩 폴백 목록 없이, 실제로 읽은 값을 옵션으로 제공해야 한다.
2. 화면 회전 수동 설정이 먹히지 않는다. 원인: QML 숫자는 D-Bus `int32`로 전송되는데 컴포지터가 `transform`을 `uint32`로만 받아 `InvalidArgs`로 거부한다. (데몬의 센서 경로는 `uint`라 적용됐던 것과 대조된다.)
3. 자동회전 좌우가 뒤바뀌었다. `right-up`이 left-up 회전으로 적용된다. `normal`/`bottom-up`은 정상. 원인: `orientationToTransform`에서 left-up↔right-up 매핑이 반대다. 올바른 물리 매핑은 left-up→1(90°), right-up→3(270°)이며 mutter와 일치한다.

## 구현할 내용

- 컴포지터가 모드를 읽어 제공한다(앱 단독 판독이 아니라 기존 app→daemon→compositor 구조 유지).
- 모드 목록이 비어 있고 현재 크기(width/height > 0)가 있으면 현재 모드를 1건(preferred+current)으로 합성해 보고한다. 임의 해상도 하드코딩 없음.
- `transform`은 `uint32`/`int32`(0~7, 음수 거부)를 모두 받고, `scale`은 `double`/`int32`를 모두 받는다(수치 강제 변환). 앱 클라이언트는 전송 전 `transform`을 `uint`로 정규화한다.
- 센서 방향 매핑을 left-up→1, right-up→3으로 바로잡는다.

## 결함별 관측된 실패 (수정 전)

- 1번: headless 스모크에서 `GetModes → (@aa{sv} [],)` 확인済.
- 2번: 수정 전 `gdbus ApplyOutput '{"transform": <1>}'`(int32) → `InvalidArgs`, `'{"transform": <uint32 1>}'` → 성공으로 대조 예정.
- 3번: 기대값을 바로잡은 `SensorMappingTest`를 수정 전 실행해 실패(red) 관측 예정.

## 테스트 계획 (유지 테스트, 기존 하네스만 사용)

- `SensorMappingTest`: left-up→1 / right-up→3 기대값 수정 (QtTest, 기존 파일).
- `DisplaySettingsClientTest`에 슬롯 추가: `toWireConfig` 순수함수 정규화 검증(transform→UInt, scale→Double 유지). 버스 불필요.
- 컴포지터 신규 `DisplayModes` 모듈(collectModes + withCurrentModeReport 순수 헬퍼) + 평범 assert 테스트(기존 `MaximizeGestureTest` 스타일). 합성 규칙과 비어 있음/0크기/비변경 케이스.
- 컴포지터 `parseConfig`를 `DisplayConfigWire` 모듈로 추출. detached `sd_bus_message`는 미지원(`-ENOTCONN`) 확인 → 메시지 순회는 얇게 두고 키별 판정·검증을 순수 함수(`applyConfigEntry`/`finalizeConfig`)로 분리해 버스 없이 단위 테스트(허용·거부 케이스, 키별 검증).
- 스모크(`/tmp/display-smoke*.sh`, 일회성): GetModes 비어 있지 않음, int32/uint32 transform 적용·유지, 재시작 복원, daemon 회수.

## 라이브러리 검토

- 기존 스택(sd-bus, QtDBus, Qt Quick)으로 해결된다. 새 외부 라이브러리 불필요.

## 문서 반영

- `docs/display/AutoRotate.md` 매핑표 수정.
- `docs/display/CompositorDisplayDbus.md`: transform/scale 수치 강제, GetModes 현재-모드 합성注.
- `docs/display/OutputControlApi.md`: `modes()` 합성注.
- `docs_agents/display-settings-bugfix.md`: 결함 4건 수정 기록 (문서 대조 포함).

## 추가 결함 4 (검증 중 발견)

- 데몬 경유 `GetModes`가 항상 빈 배열. 원인: Qt에서 `QVariantList`는 D-Bus `av`에만 매칭되고 `aa{sv}`와 불일치. 저널에서 `GetModes failed: "Unexpected reply signature: got "aa{sv}", expected "av" (QVariantList)"` 확인.
- 수정 근거 문서: freedesktop D-Bus 스펙(`aa{sv}` 유효, 와이어 유지), Qt D-Bus 타입 시스템 문서(QList 컨테이너 템플릿 특수화 제공, 스트리밍 연산자 불필요), `qDBusRegisterMetaType` 문서(메타타입 선언 + 사용 전 등록). `QList<QVariantMap>`은 Qt에 이미 메타타입 선언됨(매크로 추가 시 중복 정의 에러로 확인) → 양쪽 `main()` 등록 호출만으로 해결. `CompositorClient::modes`, `DisplayService::GetModes`를 `QList<QVariantMap>`로 교체, 앱은 QML용 `QVariantList`로 변환. QML 변경 없음.

## 구현 및 검증 결과

- 1번: `DisplayModes::withCurrentModeReport` 합성. `GetModes`가 현재 모드 1건을 돌려주고 앱 콤보박스에 뜬다. 하드코딩 목록 없음.
- 2번: 앱 `toWireConfig` uint 정규화 + 컴포지터 수치 강제(`transform`: u/0~7 i, `scale`: d/i). int32·uint32 transform 모두 적용·유지 확인.
- 3번: left-up→1, right-up→3. wayland.xml·mutter 소스·물리 유도로 대조.
- 4번: `QList<QVariantMap>` + 등록. 데몬 경유 `GetModes` 데이터 수신 확인.
- 테스트: `ctest` 8개 전부 통과(신규 `pane-display-modes`, `pane-display-config-wire` 포함), 빌드 경고 0.
- 스모크: 적용·저장·재시작 복원·에러 경로·daemon 회수·앱 기동 전부 회귀 없음.
- 교훈: 이 환경의 Qt 로그는 stderr가 아니라 유저 저널(`journalctl --user`)로 간다.
