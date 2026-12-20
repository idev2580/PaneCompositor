# 자동회전 (기울기 센서)

- 주체: settings-daemon의 `SensorMonitor`.
- 센서원: 시스템 버스의 `net.hadess.SensorProxy`
  (iio-sensor-proxy), 오브젝트 `/net/hadess/SensorProxy`.
- 방식: `ClaimAccelerometer()` 호출 후 `AccelerometerOrientation`
  속성 변경을 구독한다. sysfs 직접 판독은 하지 않는다.
- 서비스가 없으면 자동회전은 조용히 비활성화된다(로그만 남김).

## 방향 → transform 매핑

| 센서 값 | transform | 의미 |
|---|---|---|
| `normal` | 0 | 회전 없음 |
| `left-up` | 1 | 90도 |
| `bottom-up` | 2 | 180도 |
| `right-up` | 3 | 270도 |

(`wl_output_transform`의 0~3에 해당. 매핑 함수는 순수 함수로 분리되어 단위 테스트 대상이다.)

## 적용 규칙

- 센서 방향이 바뀌면 `auto_rotate`가 켜진 모든 모니터에 해당 transform을 컴포지터 D-Bus로 전송한다.
- `auto_rotate`를 새로 켜면 현재 센서 방향을 즉시 적용한다.
- 센서로 정해진 방향은 JSON의 `transform` 값을 덮어쓰지 않는다. 자동회전을 끄면 저장된 방향이 다시 유효해진다.

## 자동회전 오프셋 (`rotation_offset`)

- 자이로 실장 방향과 패널 실장 방향이 어긋난 기기를 위한 모니터별 보정값이다.
- 선택지: `0`, `90`, `180`, `270` (도). 그 외 값은 `ApplyOutput`이 거부한다.
- 최종 방향: `(sensor + offset/90) % 4`. 자동회전은 0~3(회전)만 다루며,
  수동 Orientation(0~7, flipped 포함)은 오프셋과 합성하지 않는다.
- 오프셋은 daemon이 소비한다. 컴포지터는 합성된 최종 transform만 받는다.
