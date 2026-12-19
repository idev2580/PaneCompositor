# 빠른 제어 D-Bus API (settings-daemon)

- 버스: 세션 버스. 서비스: `org.pane.Settings`
- 구현: `settings-daemon/src/{Network,Bluetooth,Brightness,Audio}Service.cpp`
- 소비자: 셸 `NetworkControl`, `BluetoothControl`, `BrightnessControl`, `AudioControl`, `RotationControl`
- 설계 결정과 이유: [설계 문서](../design/ControlPanel.md)
- 공통 규칙: 기존 Settings 인터페이스와 같이 `GetX`/`SetX` 메서드 + 변경 시그널.
  백엔드(NetworkManager, BlueZ, backlight/ddcutil-service, 사운드 서버)가 없으면
  `Available` 계열이 `false`를 돌려주고 데몬은 계속 동작한다.

## org.pane.Settings.Network — `/org/pane/Settings/Network`

NetworkManagerQt로 NetworkManager를 제어한다. 첫 번째 Wi-Fi 장치만 다룬다.

| 메서드 | 설명 |
|---|---|
| `GetWifiAvailable() → b` | Wi-Fi 장치가 있고 하드웨어 스위치가 켜져 있음 |
| `GetWifiEnabled() → b` / `SetWifiEnabled(b) → b` | 무선 켜기/끄기 (`NetworkManager::setWirelessEnabled`) |
| `GetActiveNetwork() → a{sv}` | `ssid`(s), `strength`(i, %), `state`(s: `disconnected`/`connecting`/`connected`). 없으면 빈 맵 |
| `GetNetworks() → aa{sv}` | `ssid`, `strength`, `secured`(b), `known`(b, 저장된 프로필 있음), `active`(b, 장치의 현재 연결: 연결 중 또는 연결됨), `state`(s: `connecting`/`connected`/빈 문자열), `error`(s: 그 SSID의 마지막 실패 이유, 없으면 빈 문자열). 숨김 SSID 제외. 순서: 현재 연결 → 저장됨 → 나머지, 묶음 안은 SSID 이름순 |
| `RequestScan() → b` | 스캔 요청 |
| `Connect(s ssid, s password) → b` | 저장된 프로필이 있으면 그것을 활성화(비밀번호 무시). 없으면 새 프로필 생성 후 활성화. 보안 AP에 빈 비밀번호면 `false` |
| `ConnectHidden(s ssid, s security, s password) → b` | 숨김 네트워크. `security`는 `none`/`psk`/`sae`/`wep`. 같은 SSID의 저장된 프로필이 있으면 `hidden=true`로 바꿔 활성화, 없으면 `hidden=true` 새 프로필 생성 (ControlPanel.md D46) |
| `Disconnect() → b` | 현재 연결 해제 |
| `GetPasswordRequest() → s` | NetworkManager가 비밀번호를 요청해 기다리는 SSID (없으면 빈 문자열) |
| `ProvidePassword(s ssid, s password) → b` | 그 요청에 비밀번호로 답한다. 연결에 성공하면 비밀번호를 NetworkManager 저장(psk-flags 0)으로 바꾼다 |
| `CancelPasswordRequest(s ssid) → b` | 그 요청을 취소한다 |

시그널: `WifiAvailableChanged()`, `WifiEnabledChanged()`, `ActiveNetworkChanged()`, `NetworksChanged()`,
`PasswordRequested(s ssid)`, `PasswordRequestEnded()`

- `ActiveNetworkChanged`는 `GetActiveNetwork()` 값이 실제로 바뀌었을 때만 보낸다.
- `NetworksChanged`는 첫 변경 후 300ms 동안의 변경을 모아 한 번 보낸다 (스캔은 AP마다 따로 알려온다).
- 연결 실패는 데몬 로그에 `Network: ... failed:`(D-Bus 호출 오류) 또는
  `Network: activation failed: <이유>`(장치가 Failed 상태가 됨)로 남는다.

## org.pane.Settings.Bluetooth — `/org/pane/Settings/Bluetooth`

BluezQt로 BlueZ를 제어한다. 첫 번째 어댑터를 다룬다. 데몬은 페어링 Agent
(`/org/pane/Settings/BluetoothAgent`, 기능 `DisplayYesNo`)를 기본 Agent로 등록한다.

| 메서드 | 설명 |
|---|---|
| `GetAvailable() → b` | BlueZ 동작 중이고 어댑터 있음 |
| `GetPowered() → b` / `SetPowered(b) → b` | 어댑터 전원. 켤 때 rfkill soft block이면 해제 |
| `GetDiscovering() → b`, `StartDiscovery() → b`, `StopDiscovery() → b` | 장치 검색 |
| `GetDevices() → aa{sv}` | `address`, `name`, `icon`(freedesktop 아이콘 이름), `paired`, `connected`, `state`(s: `pairing`/`connecting`/빈 문자열), `error`(s: 마지막 페어링·연결·해제·삭제 실패 이유) |
| `Pair(s address) → b` | 페어링. 성공하면 신뢰(trusted) 지정 후 연결 |
| `Connect(s) → b`, `Disconnect(s) → b`, `Forget(s) → b` | 연결/해제/페어링 정보 삭제 |
| `ReplyPairing(s address, b accept) → b` | `PairingRequested`(kind `confirm`/`authorize`)에 대한 답 |

시그널: `AvailableChanged()`, `PoweredChanged()`, `DiscoveringChanged()`, `DevicesChanged()`,
`PairingRequested(s address, s name, s kind, s passkey)`, `PairingCancelled()`

- `DevicesChanged`는 `GetDevices()`에 들어가는 값(이름, 아이콘, 페어링, 연결)이 바뀌거나 기기가
  추가·삭제될 때만, 첫 변경 후 300ms 동안의 변경을 모아 한 번 보낸다. 신호 세기(RSSI) 변화로는 보내지 않는다.
- 연결·해제·삭제 실패는 데몬 로그에 `Bluetooth: ... failed:`로 남는다.

- `kind`: `confirm`(양쪽에 같은 숫자가 보이는지 확인), `authorize`(상대가 페어링 요청),
  `display`(상대 장치에 입력할 숫자 표시. 답 불필요)
- 이미 페어링된 장치의 서비스 연결 요청은 자동 허용, 미페어링 장치는 거부.

## org.pane.Settings.Brightness — `/org/pane/Settings/Brightness`

모니터별 밝기. 출력(커넥터) 이름으로 지정한다. 값은 0.0–1.0.

| 메서드 | 설명 |
|---|---|
| `GetDevices() → aa{sv}` | `output`(s), `label`(s), `kind`(s: `backlight`/`ddc`), `internal`(b) |
| `GetBrightness(s output) → d` | 모르면 `-1.0` |
| `SetBrightness(s output, d value) → b` | 적용 후 JSON `brightness` 섹션에 모니터 ID로 저장 |

시그널: `DevicesChanged()`, `BrightnessChanged(s output)`

- 내장 화면(`eDP`/`LVDS`/`DSI` 커넥터): `/sys/class/backlight`(type이 firmware > platform > raw 순으로 선택)에서 읽고,
  logind `Session.SetBrightness("backlight", 이름, 값)`으로 쓴다.
- 외부 모니터: ddcutil-service(`com.ddcutil.DdcutilService`)의 `Detect`/`GetVcp`/`SetVcp`, VCP `0x10`.
  컴포지터 출력 정보의 `model`+`serial`과 ddcutil의 `model_name`+`serial_number`가 같으면 같은 모니터로 본다.
  시리얼이 없으면 그 모델을 가진 DDC 모니터가 하나뿐일 때만 연결한다.
- 저장값은 데몬 시작·모니터 연결 때 다시 적용한다.
- 내장 화면 밝기가 Pane 밖에서 바뀌면(커널이 보내는 backlight udev `change` 이벤트, libudev로 감시) 값이 달라졌을 때 `BrightnessChanged`를 보낸다. 이 값은 저장하지 않는다 (ControlPanel.md D48).

## org.pane.Settings.Audio — `/org/pane/Settings/Audio`

libpulse로 출력 장치(sink) 볼륨을 다룬다 (PipeWire에서는 pipewire-pulse 경유). 데몬 JSON에 저장하지 않는다.

| 메서드 | 설명 |
|---|---|
| `GetAvailable() → b` | 사운드 서버 연결됨 |
| `GetDevices() → aa{sv}` | `device`(s, sink 이름), `label`(s), `default`(b) |
| `GetDefaultDevice() → s` | 기본 출력 장치 |
| `SetDefaultDevice(s) → b` | 기본 출력 장치를 바꾸고, 저장된 스트림 대상도 옮긴다 (ControlPanel.md D41) |
| `GetVolume(s) → d` / `SetVolume(s, d) → b` | 0.0–1.0 (`PA_VOLUME_NORM` 기준, 채널 평균) |
| `GetMuted(s) → b` / `SetMuted(s, b) → b` | 음소거 |

시그널: `AvailableChanged()`, `DevicesChanged()`, `VolumeChanged()`

## org.pane.Settings.Battery — `/org/pane/Settings/Battery`

UPower `DisplayDevice`를 읽는다 (ControlPanel.md D43).

| 메서드 | 설명 |
|---|---|
| `GetState() → a{sv}` | `present`(b), `percentage`(d, 0–100) |

시그널: `StateChanged()`

## org.pane.Settings.Display 추가 키

`GetOutput`이 `internal`(b)을 추가로 돌려준다. 내장 화면이면 `true`. 셸의 자동회전 버튼이 이 화면의 `auto_rotate`를 `ApplyOutput`으로 바꾼다.
