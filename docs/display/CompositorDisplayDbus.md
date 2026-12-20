# org.pane.Compositor.Display (컴포지터)

- 버스: 세션 버스. 세션 버스가 없으면 D-Bus 없이도 컴포지터는 계속 동작한다.
- 서비스: `org.pane.Compositor`
- 경로: `/org/pane/Compositor/Display`
- 구현: `compositor/src/DisplayDbus.cpp` (sd-bus, Wayland 이벤트 루프에서 직접 구동. 스레드 없음)

## 메서드

### GetOutputs

- 시그니처: `GetOutputs() → as`
- 현재 출력(커넥터) 이름 목록을 반환한다. 예: `["HDMI-A-1", "eDP-1"]`.

### GetOutput

- 시그니처: `GetOutput(s name) → a{sv}`
- 출력 현재 상태 딕셔너리를 반환한다. 키와 타입은 고정이다.

| 키 | 타입 | 의미 |
|---|---|---|
| `name` | `s` | 커넥터 이름 |
| `description` | `s` | 패널 설명 (없으면 `""`) |
| `make` | `s` | 제조사 (EDID, 모르면 `""`) |
| `model` | `s` | 모델명 (EDID, 모르면 `""`) |
| `serial` | `s` | 시리얼 (EDID, 없으면 `""`) |
| `width` | `i` | 현재 너비(px) |
| `height` | `i` | 현재 높이(px) |
| `refresh` | `i` | 현재 주사율(mHz, 모르면 0) |
| `scale` | `d` | 현재 배율 |
| `transform` | `u` | 방향. `wl_output_transform` 값 0~7 |
| `x` | `i` | 레이아웃 X 좌표 |
| `y` | `i` | 레이아웃 Y 좌표 |
| `enabled` | `b` | 출력 켜짐 여부 |
| `primary` | `b` | 메인 화면 여부 |

- 모르는 이름 → `UnknownOutput` 에러.

### GetModes

- 시그니처: `GetModes(s name) → aa{sv}`
- 백엔드가 보고한 모드 목록을 반환한다. 각 원소의 키는 고정이다.
- 모드 목록을 보고하지 않는 백엔드에서는 현재 모드를 1건(`preferred`+`current`)으로 합성해 보고한다. 임의 해상도를 지어내지 않는다.

| 키 | 타입 | 의미 |
|---|---|---|
| `width` | `i` | 너비(px) |
| `height` | `i` | 높이(px) |
| `refresh` | `i` | 주사율(mHz) |
| `preferred` | `b` | 권장 모드 여부 |
| `current` | `b` | 현재 적용 중 여부 |

- 모르는 이름 → `UnknownOutput` 에러.

### ApplyOutput

- 시그니처: `ApplyOutput(s name, a{sv} config) → b`
- 부분 변경 딕셔너리를 적용한다. 없는 키는 건드리지 않는다.

| 키 | 타입 | 규칙 |
|---|---|---|
| `width` | `i` | `height`와 함께 필수. 양수 |
| `height` | `i` | `width`와 함께 필수. 양수 |
| `refresh` | `i` | 생략·0이면 해당 해상도의 기존 모드 중 선택. 0 이상 |
| `scale` | `d` (`i`도 허용) | 양의 유한수 |
| `transform` | `u` (0~7 `i`도 허용) | 0~7 |
| `x` | `i` | `y`와 함께 필수 |
| `y` | `i` | `x`와 함께 필수 |
| `enabled` | `b` | 출력 켜기/끄기 |

- 모드 선택: `(width, height, refresh)` 완전 일치가 있으면 사용. `refresh`가 0이면 같은 해상도 중 현재 모드 → 권장 모드 → 첫 번째 순으로 선택. 일치 모드가 없으면 custom mode로 시도한다.
- 적용 순서: 출력 상태 commit 먼저, 성공 시에만 레이아웃 위치 이동.
- 반환: 백엔드 적용 성공 시 `true`, 백엔드가 거부하면 `false`.
- 모르는 이름 → `UnknownOutput` 에러. 위 표에 있는 키의 타입 불일치·짝 깨짐(width만, x만 등)·범위 위반 → `InvalidArgs` 에러.
- 위 표에 없는 키는 값의 타입과 상관없이 무시하고 나머지 키는 그대로 적용한다. 무시한 키는 컴포지터 로그에 `ApplyOutput <출력>: ignoring unknown config key '<키>'`로 남는다. 이유: [설계 문서: 디스플레이 설정 키](../design/DisplayConfigKeys.md).

### SetPrimary / GetPrimary

- 시그니처: `SetPrimary(s name) → b`, `GetPrimary() → s`
- 메인 화면을 지정·조회한다. `SetPrimary("")`는 해제로 항상 성공한다.
- 존재하지 않는 이름 → `UnknownOutput` 에러. 성공 시 `true`.
- 메인 화면은 컴포지터가 이름으로 추적한다. 기본 배치 영역(`placementArea(nullptr)`)의 기준 출력 선택에 사용되며, 미지정 시 기존처럼 중앙 출력을 쓴다.

### GetTouchDevices

- 시그니처: `GetTouchDevices() → aa{sv}`
- 터치 기기 목록을 반환한다. 각 원소는 `name`(표시 이름, `s`)과
  `id`(안정 식별자, `s`, 형식은 `TouchMapping.md`)다.

### GetOutputTouch / SetOutputTouch

- 시그니처: `GetOutputTouch(s name) → as`, `SetOutputTouch(s name, as touches) → b`
- 화면별 터치 지정(수동·자동 합성 결과)을 조회·지정한다.
- `SetOutputTouch` 빈 목록 = 수동 지정 해제(자동으로 복귀). 성공 시 `true`와 `OutputChanged(name)`.
- 모르는 출력 → `UnknownOutput` 에러. 모르는 터치 이름 → `InvalidArgs` 에러.

### GetXwaylandScaleApps / SetXwaylandScaleApps

- 시그니처: `GetXwaylandScaleApps() → b`, `SetXwaylandScaleApps(b scaleApps) → b`
- X11 앱(Xwayland)을 화면 배율만큼 키울지 조회·지정한다. 기본은 `false`(키우지 않음).
  - `false`: X11 앱 픽셀 1개 = 실제 화면 픽셀 1개. 선명하지만 배율이 걸린 화면에서는 작게 보인다.
  - `true`: 화면 배율만큼 늘려 그린다. 크기는 Wayland 앱과 맞지만 흐릿하다.
- 바로 적용된다. 컴포지터는 값을 저장하지 않는다(저장·시작 시 적용은 설정 데몬 담당).
- `SetXwaylandScaleApps`는 항상 `true`를 반환하고, 값이 바뀌었을 때만 `XwaylandScaleAppsChanged`를 보낸다.
- 동작 원리: [설계 문서 X4](../design/Xwayland.md)

## 시그널

| 시그널 | 시그니처 | 발생 시점 |
|---|---|---|
| `OutputsChanged` | `()` | 출력 추가·제거 |
| `OutputChanged` | `(s name)` | `ApplyOutput` 성공, primary 변경, 터치 지정 변경 |
| `TouchDevicesChanged` | `()` | 터치 기기 추가·제거 |
| `XwaylandScaleAppsChanged` | `()` | X11 앱 키우기 설정 변경 |

## 에러

| 에러 이름 | 의미 |
|---|---|
| `org.pane.Compositor.Display.UnknownOutput` | 존재하지 않는 출력 이름 |
| `org.freedesktop.DBus.Error.InvalidArgs` | 인자·키·타입·값 범위 오류 |
