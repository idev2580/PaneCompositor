# org.pane.Settings.Display (settings-daemon)

- 버스: 세션 버스.
- 서비스: `org.pane.Settings`
- 경로: `/org/pane/Settings/Display`
- 구현: `settings-daemon/` (QtDBus, `QCoreApplication` 기반)
- 역할: application의 변경을 받아 JSON에 저장하고, 컴포지터 D-Bus로 적용을 전달한다. 컴포지터를 직접 건드리는 주체는 daemon뿐이다.

## 메서드

컴포지터 인터페이스와 동일한 6개 메서드를 제공한다. 차이점만 기술한다.

### GetOutputs / GetModes / GetPrimary

- 컴포지터 값을 그대로 전달(프록시)한다.

### GetOutput

- 컴포지터 상태에 daemon 보관 키를 덧붙여 반환한다.

| 추가 키 | 타입 | 의미 |
|---|---|---|
| `auto_rotate` | `b` | 자동회전 켜짐 여부 (모니터 ID별 저장값) |
| `rotation_offset` | `i` | 자동회전 오프셋. 0/90/180/270 중 하나 (없으면 0 취급) |
| `touch` | `as` | 수동 터치 지정 (모니터 ID별 저장값, 없으면 자동) |
| `touch_effective` | `as` | 실제 적용 중인 터치 (수동·자동 합성 결과) |
| `monitor_id` | `s` | 모니터 고유 ID. `mon:<커넥터>\|<이름>\|<시리얼>` (빈 부분 허용) |

### ApplyOutput

- `auto_rotate`·`rotation_offset` 키는 daemon이 소비하고 컴포지터에는 전달하지 않는다. 나머지 하드웨어 키는 컴포지터로 전달한다. `rotation_offset`이 0/90/180/270이 아니면 `false`로 거부한다.
- 순서: 모니터 ID 키로 JSON 저장 먼저(`x`/`y`는 저장하지 않음), 저장된 값으로 컴포지터에 적용 요청.
- `auto_rotate`를 켜면 현재 센서 방향을 즉시 해당 출력에 적용한다.
- 반환: 컴포지터 적용 성공 시 `true`. daemon은 저장과 전달만 하고 하드웨어 판정은 컴포지터 결과로 본다.

### SetPrimary

- primary를 모니터 ID로 JSON에 저장하고, 커넥터 이름으로 컴포지터에 전달한다.

### GetTouchDevices / GetOutputTouch / SetOutputTouch

- `GetTouchDevices() → aa{sv}`, `GetOutputTouch(s) → as`는 컴포지터 값을 그대로 전달한다.
- `SetOutputTouch(s, as) → b`는 컴포지터에 먼저 전달하고, 성공하면 모니터 ID 키로 저장한다
  (빈 목록이면 `touch` 키 삭제). 저장된 지정은 시작·핫플러그·기기 변경 때 다시 밀어넣는다.

### GetXwaylandScaleApps / SetXwaylandScaleApps

- `GetXwaylandScaleApps() → b`: 컴포지터 값을 반환한다. 컴포지터에 물을 수 없으면 저장값(없으면 `false`).
- `SetXwaylandScaleApps(b) → b`: `xwayland.scale_apps`로 먼저 저장하고 컴포지터에 전달한다. 반환값은 컴포지터 결과.
- 시작할 때 저장값(없으면 `false`)을 컴포지터에 적용한다.

## 시그널

- `OutputsChanged()`, `OutputChanged(name)`, `TouchDevicesChanged()`, `XwaylandScaleAppsChanged()`: 컴포지터 시그널을 구독해 그대로 다시 내보낸다. application은 daemon 시그널만 구독하면 된다.

## 시작·핫플러그 동작

1. JSON을 읽는다.
2. 컴포지터 이름이 버스에 나타날 때까지 재시도하며 기다린다.
3. 현재 연결된 출력에 저장된 설정을 적용한다.
4. 이후 `OutputsChanged`를 받으면 새로 나타난 출력에 저장된 설정을 적용한다.
