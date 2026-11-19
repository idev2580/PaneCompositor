# org.pane.Compositor.Inputs (컴포지터)

- 버스: 세션 버스. 세션 버스가 없으면 D-Bus 없이도 컴포지터는 계속 동작한다.
- 서비스: `org.pane.Compositor.Inputs` (Display와 별개 이름: sd-bus 연결 하나가
  잘 알려진 이름 하나만 소유하므로 `org.pane.Compositor`를 공유할 수 없다)
- 경로: `/org/pane/Compositor/Inputs`
- 구현: `compositor/src/InputDbus.cpp` (sd-bus, Wayland 이벤트 루프에서 직접 구동. 스레드 없음)

## 메서드

### GetTapToClick

- 시그니처: `GetTapToClick() → b`
- 전역 탭투클릭 설정값을 반환한다. 기본값 `true`.

### SetTapToClick

- 시그니처: `SetTapToClick(b enabled) → b`
- 전역 탭투클릭을 켜고 끈다. 탭을 지원하는 모든 터치패드에 즉시 적용한다
  (1핑거=좌클릭, 2핑거=우클릭 LRM 맵). 항상 `true`.
- 적용 후 `TapToClickChanged`를 방출한다.

## 시그널

### TapToClickChanged

- 시그니처: `TapToClickChanged()`
- `SetTapToClick`으로 값이 바뀔 때마다 방출한다.
