# 화면 설정 결함 4건 수정 기록 (회전 방향·모드 조회·wire 타입)

- 일자: 2026-11-18 (UTC)
- 범위: `compositor/{include,src}/pane/Display{Modes,ConfigWire,Dbus}.*`, `compositor/src/Output.cpp`, `settings-daemon/src/{SensorMonitor,DisplayService,CompositorClient}.cpp`, `settings-application/src/DisplaySettingsClient.cpp`, 각 테스트
- 발단: dev-prompt-27 구현 후 사용자 보고 3건 + 검증 중 발견 1건 (dev-prompt-28)
- 결론: 4건 모두 수정·검증 완료. 방향 뒤집기는 Wayland 공식 문서·mutter 소스로 대조했고, QtDBus 수정은 Qt 공식 문서·freedesktop 스펙을 근거로 했다.

## 1. 자동회전 좌우 뒤바뀜 (사용자 보고)

- 증상: `right-up`인데 화면이 left-up 회전으로 돌아감. `normal`/`bottom-up`은 정상.
- 원인: [SensorMonitor.cpp](/home/idev/Projects/PaneCompositor/settings-daemon/src/SensorMonitor.cpp)의 `orientationToTransform`이 right-up→1, left-up→3으로 매핑. 회전 방향을 반대로 잡은 것. 0°는 항등원, 180°는 방향을 뒤집어도 같아서 둘만 멀쩡해 보인 것.
- 수정: left-up→1, right-up→3.

### 문서 대조 (수정 근거)

| 근거 | 내용 |
|---|---|
| `wayland.xml` (`wl_output.transform`, 로컬 `/usr/share/wayland/wayland.xml` 확인) | 1 = 90° 반시계, 3 = 270° 반시계. "transformation applied to buffer contents" |
| mutter `meta_orientation_to_transform` (GNOME 공식 소스) | `LEFT_UP→90`, `RIGHT_UP→270`, `BOTTOM_UP→180` |
| iio-sensor-proxy `net.hadess.SensorProxy.xml` | 방향값 이름 정의 (`normal`, `bottom-up`, `left-up`, `right-up`) |
| 물리 유도 | left edge가 위 = 기기를 시계방향 90° 회전 → 화면은 반시계 90°(=1)로 보상. right-up은 반대로 3 |

네 근거가 모두 left-up→1, right-up→3으로 일치한다.

## 2. 수동 회전이 먹히지 않음 (사용자 보고)

- 증상: 앱에서 방향을 바꿔도 적용 안 됨. 자동회전(센서 경로)은 방향만 틀리고 적용은 됐음.
- 원인: QML 숫자는 D-Bus `int32`로 전송되는데 컴포지터 `parseConfig`가 `transform`을 `uint32`로만 허용해서 `InvalidArgs`로 거부. 센서 경로는 데몬이 `uint`로 만들어 보내서 적용됐던 것. 수정 전 재현: `'{"transform": <1>}'` → InvalidArgs, `'{"transform": <uint32 1>}'` → 성공.
- 수정(2층):
  - 앱 [DisplaySettingsClient.cpp](/home/idev/Projects/PaneCompositor/settings-application/src/DisplaySettingsClient.cpp): 전송 전 `transform`을 `uint`로 정규화하는 `toWireConfig` 추가.
  - 컴포지터 [DisplayConfigWire.cpp](/home/idev/Projects/PaneCompositor/compositor/src/DisplayConfigWire.cpp): `transform`은 `uint32`/0~7 `int32` 허용, `scale`은 `double`/`int32` 허용(수치 강제 변환). 범위 밖·음수·잘못된 타입은 계속 거부.
- 파싱 로직은 `DisplayDbus.cpp`에서 `DisplayConfigWire` 모듈로 추출했고, 키별 판정(`applyConfigEntry`)·교차 검증(`finalizeConfig`)은 sd-bus 메시지 없이 테스트 가능한 순수 함수로 분리했다. detached `sd_bus_message`는 `-ENOTCONN`으로 미지원임을 확인하고 이 방식을 택했다.

## 3. 해상도·주사율 옵션을 못 얻음 (사용자 보고)

- 증상: 모드 목록을 보고하지 않는 백엔드(headless 등)에서 `GetModes`가 빈 배열이라 앱 콤보박스가 빔. 수정 전 재현: `GetModes → (@aa{sv} [],)`.
- 원인: `Output::modes()`가 백엔드 `wl_list`만 그대로 돌려줌.
- 수정: [DisplayModes.cpp](/home/idev/Projects/PaneCompositor/compositor/src/DisplayModes.cpp)의 `withCurrentModeReport`가 목록이 비었고 현재 크기(`width`/`height` > 0)가 있으면 현재 모드를 1건(`preferred`+`current`)으로 합성해 보고. 하드코딩 해상도 목록 없음. 있는 목록은 손대지 않고, 현재 크기마저 없으면 빈 채로 둔다.
- 구조는 유지한다: 앱 단독 판독이 아니라 app→daemon→compositor로 컴포지터가 읽어 제공한다.

## 4. 데몬 경유 `GetModes`가 항상 빔 (검증 중 발견)

- 증상: 컴포지터 직접 호출은 모드가 나오는데 데몬 경유는 `(@av [],)`.
- 원인: Qt에서 `QVariantList`는 D-Bus `av`에만 매칭되고 `aa{sv}`와는 시그니처 불일치. 저널에서 `GetModes failed: "Unexpected reply signature: got "aa{sv}", expected "av" (QVariantList)"` 확인. 빈 배열일 때는 실패해도 겉으로 같아 보여서 묻혀 있었음.
- 수정(문서 근거):
  - freedesktop D-Bus 스펙: `aa{sv}`는 유효한 시그니처(array 원소는 single complete type, dict entry는 array 안에만). 와이어 형식 유지.
  - Qt D-Bus 타입 시스템 문서: QList/QMap 컨테이너는 템플릿 특수화가 제공되므로 스트리밍 연산자를 직접 쓸 필요 없음.
  - `qDBusRegisterMetaType` 문서: 사용 전 메타타입 선언 + 등록 필요. `QList<QVariantMap>`은 Qt에 이미 메타타입 선언돼 있음(매크로 추가 시 중복 정의 에러로 확인) → 양쪽 `main()`의 `qDBusRegisterMetaType<QList<QVariantMap>>()` 등록 호출만으로 충분.
  - `CompositorClient::modes`, `DisplayService::GetModes`를 `QList<QVariantMap>`로 교체. 앱은 QML용으로 `QVariantList`로 변환해 담는다. QML 변경 없음.

## 테스트

| 테스트 | 종류 | 커버 |
|---|---|---|
| `pane-sensor-mapping` | 기존 QtTest, 기대값 수정 | left-up→1, right-up→3 + 미지정 방향 거부 |
| `pane-settings-client` +`wireConfigTypes` | 기존 파일에 슬롯 추가, 버스 불필요 | `toWireConfig` 정규화(transform→UInt 등) |
| `pane-display-modes` | 신규, 기존 plain-assert 스타일 | 수집(현재 표시 포함), 합성, 비변경 통과, 0크기 미합성 |
| `pane-display-config-wire` | 신규, plain-assert, 버스 불필요 | 키별 허용·거부 20여 케이스(강제 변환 포함) |
| 스모크(`/tmp`, 일회성) | headless 격리 버스 | 데몬 경유 GetModes 데이터 확인, int32/uint32 transform 적용·유지, 저장·재시작 복원, 에러 경로, daemon 회수, 앱 기동 |

- 전체 `ctest` 8개 통과, 빌드 경고 0, `qmllint` 통과.
- 교훈: 이 환경의 Qt 로그는 stderr가 아니라 유저 저널(`journalctl --user`)로 간다. 데몬/앱 로그는 저널에서 볼 것.
