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
| `auto_rotate` | `b` | 자동회전 켜짐 여부 |

### ApplyOutput

- `auto_rotate` 키는 daemon이 소비하고 컴포지터에는 전달하지 않는다. 나머지 하드웨어 키는 컴포지터로 전달한다.
- 순서: JSON 저장 먼저, 저장된 값으로 컴포지터에 적용 요청.
- `auto_rotate`를 켜면 현재 센서 방향을 즉시 해당 출력에 적용한다.
- 반환: 컴포지터 적용 성공 시 `true`. daemon은 저장과 전달만 하고 하드웨어 판정은 컴포지터 결과로 본다.

### SetPrimary

- primary를 JSON에 저장하고 컴포지터에 전달한다.

## 시그널

- `OutputsChanged()`, `OutputChanged(name)`: 컴포지터 시그널을 구독해 그대로 다시 내보낸다. application은 daemon 시그널만 구독하면 된다.

## 시작·핫플러그 동작

1. JSON을 읽는다.
2. 컴포지터 이름이 버스에 나타날 때까지 재시도하며 기다린다.
3. 현재 연결된 출력에 저장된 설정을 적용한다.
4. 이후 `OutputsChanged`를 받으면 새로 나타난 출력에 저장된 설정을 적용한다.
