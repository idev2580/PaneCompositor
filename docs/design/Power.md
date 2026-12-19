# 전원 버튼과 덮개 동작 (요구사항 14번)

요청 원문(`prompts/dev-prompt-54.md` 14번): 전원버튼 누르면 화면 끄고 다시 누르면 켜는 옵션.
나중에 절전과도 연결할 것. 노트북 덮개 덮을 시의 행동 설정도 같은 곳에서 함.

## 결정

- P1. 설정앱 "Power" 페이지 하나에 전원 버튼 동작과 덮개 동작을 같이 둔다.
- P2. 동작 목록은 하나(`PowerAction`)를 두 설정이 같이 쓴다. 값 이름은 D-Bus와 설정 파일에서 문자열로 쓴다.

  | 값 | 전원 버튼 | 덮개 닫기 |
  |---|---|---|
  | `system` (기본) | logind가 처리 (logind.conf `HandlePowerKey=`, 보통 전원 끄기) | logind가 처리 (`HandleLidSwitch=`, 보통 절전) |
  | `screen_off` | 누르면 모든 화면 끄기, 다시 누르면 켜기 | 내장 화면(eDP·LVDS·DSI) 끄기, 덮개를 열면 켜기 |
  | `ignore` | 제공 안 함 | 아무것도 안 함 |

- P3. `system`이 아니면 컴포지터가 logind의 하위 수준 억제 잠금(`handle-power-key`, `handle-lid-switch`,
  `Inhibit(..., "block")`)을 잡아 logind가 그 이벤트를 처리하지 않게 하고, 컴포지터가 직접 처리한다.
  하위 수준 잠금은 `LidSwitchIgnoreInhibited=`와 관계없이 항상 지켜진다(logind.conf(5)).
  중첩·headless 실행(wlroots 세션 없음)에서는 호스트의 키를 뺏지 않도록 잠금을 잡지 않는다.
- P4. 화면 끄기는 wlroots 출력을 비활성화하는 것이다(디스플레이 설정의 `enabled`와 별개).
  꺼진 동안 들어온 디스플레이 설정(모드·배율·회전·enabled)은 보관했다가 켤 때 적용하고,
  `GetOutputs`는 설정상의 상태를 계속 보고한다. 꺼진 동안 꽂은 모니터도 꺼진 채로 둔다.
- P5. 전원 버튼으로 화면을 끈 동안 터치·마우스·키 입력(전원 키 제외)은 앱에 전달하지 않는다.
  화면은 전원 버튼으로만 다시 켠다.
- P6. 절전 연결(나중): `PowerAction`에 `suspend`를 더하고, 컴포지터 `PowerManager::handlePowerKey`·
  `handleLidSwitch`에 경우 하나씩, 데몬 `PowerService`의 허용 목록, 설정앱 선택지에 하나씩 더한다.
- P7. 다른 기능(잠금화면 등)이 같은 화면 끄기 경로를 쓰도록 컴포지터가 `SetScreenOff(b)`와
  `ScreenOffChanged(b)` 시그널을 제공한다. `SetScreenOff(true)`로 끈 화면도 전원 버튼으로 켠다.

P2의 덮개 선택지, 덮개를 닫을 때 외부 모니터를 같이 끌지, P5의 꺼진 동안 입력 처리는
사용자 확인을 기다리는 중이며 추천안으로 구현했다.

## 구성

```
설정앱 PowerDetail --(Set*Action)--> 데몬 PowerService --(저장: "power" 섹션)--> JSON
                                          └--(Set*Action)--> 컴포지터 PowerDbus --> PowerManager
컴포지터 Keyboard (KEY_POWER) ─┐
컴포지터 Switch (libinput 덮개) ┴--> PowerManager --> Output::setScreenOff / LogindInhibitor
```

- 컴포지터: `PowerAction`, `PowerManager`, `LogindInhibitor`, `PowerDbus`, `Switch`,
  `Output::setScreenOff`, 입력 차단은 `Keyboard`·`Cursor`·`Touch`·`PointerGestures`.
- 데몬: `PowerService`(`org.pane.Settings.Power`), `PowerClient`, `SettingsStore` `power` 섹션.
- 설정앱: `PowerSettingsClient`, `PowerDetail.qml`.
