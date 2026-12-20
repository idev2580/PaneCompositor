# 설계 문서: 컴포지터 디스플레이 설정 키 처리

- 관련 요청: `prompts/dev-prompt-38.md`
- 기준 브랜치: `qt`
- 상태: 구현 완료 (2026-12-18). 결정이 내려질 때마다 이 문서의 "결정 기록"에 추가한다.
- API 상세: [컴포지터 디스플레이 D-Bus](../display/CompositorDisplayDbus.md)

## 배경

데몬은 모니터별 저장 항목(`monitors.<id>`) 하나에 컴포지터 키(`width`, `transform` 등)와
데몬 자신의 키(`auto_rotate`, `rotation_offset`, `touch`)를 함께 보관한다.
수정 전에는 다음 두 문제가 겹쳐 있었다.

1. 데몬 시작 시 저장값 복원(`Daemon::applyStoredConfigs`)은 `auto_rotate`만 빼고 나머지를
   그대로 `ApplyOutput`에 보냈다. 그래서 `rotation_offset`이나 `touch`가 저장된 모니터는
   이 키들도 함께 전송됐다. (`DisplayService::ApplyOutput` 경로는 `auto_rotate`와
   `rotation_offset`을 뺐지만 경로마다 빼는 키가 달랐다.)
2. 컴포지터(`DisplayConfigWire`)는 모르는 키가 하나라도 있으면 `InvalidArgs`로 설정 전체를
   거부했다. `touch`처럼 i/u/d/b가 아닌 타입(`as`)은 "Malformed config entry"로 거부했다.

결과: 그런 모니터는 해상도·배율·위치 같은 정상 설정까지 복원되지 않았다.

## 결정 기록

각 항목: 결정 / 이유 / 결정일.

### K1. 컴포지터는 모르는 키를 무시하고 나머지를 적용한다

- 결정: `ApplyOutput`의 a{sv}에서 컴포지터가 모르는 키는 값의 타입과 상관없이 무시하고 로그만
  남긴다. 나머지 키는 그대로 검사·적용한다. 알려진 키의 타입 불일치·범위 위반·짝 깨짐은
  지금처럼 `InvalidArgs`로 거부한다.
- 이유: 모르는 키 하나 때문에 멀쩡한 설정까지 버리는 것은 과한 반응이다. 알려진 키의 오류는
  잘못된 값을 적용할 위험이 있어 계속 거부하지만, 모르는 키는 적용할 내용 자체가 없으므로
  무시해도 화면 상태가 틀어지지 않는다. (사용자 결정, 2026-12-18)
- 결정일: 2026-12-18

### K2. i/u/d/b 외 타입의 값은 건너뛰고 키 판정에 맡긴다

- 결정: `parseDisplayConfig`는 variant 안의 타입이 i/u/d/b가 아니면 `sd_bus_message_skip`
  (types = NULL: 임의 타입 원소 하나를 건너뜀)으로 값을 건너뛰고 `ConfigEntry::type`을 0으로
  넘긴다. 모르는 키면 K1에 따라 무시되고, 알려진 키면 기존 타입 검사에서 거부된다.
- 이유: 타입 판정을 파서와 키 판정 두 곳에 나누지 않고 `applyConfigEntry` 한 곳에 둔다.
  그래야 `touch`(`as`)처럼 모르는 키가 타입 때문에 다시 전체 거부를 일으키지 않는다.
- 결정일: 2026-12-18

### K3. 무시한 키의 로그 수준은 `WLR_INFO`

- 결정: `DisplayDbus::methodApplyOutput`에서 무시한 키마다
  `wlr_log(WLR_INFO, "ApplyOutput %s: ignoring unknown config key '%s'", ...)`를 남긴다.
- 이유: wlroots 로그 수준은 `WLR_SILENT`, `WLR_ERROR`, `WLR_INFO`, `WLR_DEBUG`뿐이고 경고
  수준이 없다. 요청이 실패하지 않으므로 `WLR_ERROR`는 맞지 않고, 이 저장소에서 "무시"를
  알리는 기존 로그(`Server.cpp`의 "Ignoring unsupported input device")도 `WLR_INFO`를 쓴다.
  컴포지터는 `WLR_DEBUG`로 로그를 초기화하므로(`main.cpp`) 이 로그는 항상 보인다.
- 결정일: 2026-12-18

### K4. 데몬은 컴포지터 키만 보낸다 (한 곳에서 거름)

- 결정: 컴포지터가 받는 키 목록(`width`, `height`, `refresh`, `scale`, `transform`, `x`, `y`,
  `enabled`)을 `CompositorConfigKeys`에 두고, `CompositorClient::applyOutput`이 보내기 직전에
  이 목록으로 거른다. 걸러진 키는 `qDebug`로 남긴다.
- 이유: 데몬에서 컴포지터 `ApplyOutput`을 부르는 곳은 `CompositorClient::applyOutput` 하나뿐이고
  (셸·설정 앱은 데몬의 `org.pane.Settings.Display`를 부른다), 저장 복원·설정 앱·자동회전 등
  모든 경로가 이 함수를 지난다. 여기서 거르면 경로마다 빼는 키를 따로 관리하다 생긴 1번 문제가
  다시 생기지 않는다. 데몬 키는 데몬이 일부러 같은 맵에 보관하는 것이므로 경고가 아닌 디버그 로그다.
- 결정일: 2026-12-18

### K5. 두 쪽을 모두 고친다

- 결정: K1(컴포지터 관대화)과 K4(데몬 필터)를 함께 적용한다.
- 이유: K4만 있으면 다른 클라이언트나 이후 데몬 버전이 새 키를 보낼 때 같은 전체 거부가 생긴다.
  K1만 있으면 데몬이 의미 없는 키를 계속 보내 로그가 쌓인다. (사용자 결정, 2026-12-18)
- 결정일: 2026-12-18

## 남은 항목

- 없음.
