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
  실제 seat에서 잠금을 못 잡으면(polkit 거부 등) logind와 컴포지터가 같이 동작하지 않도록
  그 이벤트는 `system`처럼 logind에 맡기고, 설정 적용 D-Bus 호출은 `false`를 돌려준다(값은 저장됨).
  화면이 꺼진 동안에는 동작이 `system`이어도 `handle-power-key` 잠금을 잡는다(켜려고 누른 전원 키로
  logind가 전원을 끄지 않게).
- P4. 화면 끄기는 wlroots 출력을 비활성화하는 것이다(디스플레이 설정의 `enabled`와 별개).
  꺼진 동안 들어온 디스플레이 설정(모드·배율·회전·enabled)은 보관했다가 켤 때 적용하고,
  `GetOutputs`는 설정상의 상태를 계속 보고한다. 꺼진 동안 꽂은 모니터도 꺼진 채로 둔다.
- P5. 전원 버튼으로 화면을 끈 동안 터치·마우스·키 입력이 오면 화면을 다시 켠다. 화면을 켠 그 입력은
  앱에 전달하지 않는다(누른 키·버튼의 떼기, 터치의 이동·떼기, 제스처 전체까지 버림). (2026-12-20 사용자 선택)
- P6. 절전 연결(나중): `PowerAction`에 `suspend`를 더하고, 컴포지터 `PowerManager::handlePowerKey`·
  `handleLidSwitch`에 경우 하나씩, 데몬 `PowerService`의 허용 목록, 설정앱 선택지에 하나씩 더한다.
- P7. 다른 기능(잠금화면 등)이 같은 화면 끄기 경로를 쓰도록 컴포지터가 `SetScreenOff(b)`,
  `GetScreenOff()`, `ScreenOffChanged(b)`를 제공한다. 이 값은 "전원 버튼(또는 SetScreenOff)으로 모든 화면이
  꺼짐"이고, 덮개로 내장 화면만 꺼진 것은 포함하지 않는다. `SetScreenOff(true)`로 끈 화면도 전원 버튼으로 켠다.
- P8. 화면이 꺼질 때 진행 중이던 터치 접촉과 터치 끌기는 취소하고, 꺼진 동안 시작된 제스처는
  끝까지 버린다. 꺼진 동안의 수정키 변화는 켤 때 한 번에 보낸다.
- P9. 꺼진 동안 꽂은 모니터는 켜지 않은 채로 추가했다가(가능한 경우) 화면을 켤 때 기본 모드로 켠다.
  꺼진 동안 들어온 디스플레이 설정은 미리 시험(test commit)해서 안 되는 값은 바로 거절한다.
  켤 때 실패하면 꺼지기 전 모드로 다시 시도한다.
- P10. 덮개 스위치 장치가 사라지면(VT 전환 등) 덮개가 열린 것으로 본다. 다시 나타날 때 닫혀 있으면
  libinput이 닫힘을 다시 알린다. 다른 VT에 있는 동안은 출력 변경이 실패하므로, 세션이 다시 활성화되면
  모든 출력의 켜짐/꺼짐을 다시 맞추고, 그동안 자동끄기 타이머는 멈춘다.
  덮개를 열면 자동끄기로 꺼진 화면도 켠다.

- P11. 화면 자동끄기(잠금화면 15번 답 "화면 자동끄기"를 전원 페이지에 둠, 2026-12-20 사용자 답):
  전원 페이지에서 시간(안 함 / 1·2·5·10·15·30분, 기본 안 함)을 고르고, 컴포지터가 마지막 터치·마우스·키
  입력 뒤 그 시간이 지나면 `setScreenOff(true)`와 같은 경로로 모든 화면을 끈다. 켜는 방식은 P5와 같다.
  누름뿐 아니라 터치 이동·떼기, 키·버튼 떼기, 제스처 진행도 입력으로 센다(긴 터치 중에 꺼지지 않게).
  화면이 꺼질 때 진행 중인 창 이동·크기 조절도 취소한다.
  자동잠금은 잠금화면 쪽이 `ScreenOffChanged(true)` 이후 시간을 재서 건다.

알려진 한계: 꺼진 화면도 출력 배치(layout)에는 남는다(디스플레이 설정에서 끈 모니터와 같은 기존 동작).
덮개를 닫아 내장 화면만 끈 상태에서 외부 모니터를 쓰면 커서와 창이 꺼진 내장 화면 영역으로 갈 수 있다.
자동끄기는 앱의 화면 꺼짐 방지 요청(idle-inhibit 프로토콜, 동영상 재생 등)을 아직 보지 않는다.

P2의 덮개 선택지(시스템 기본 / 화면 끄기 / 아무것도 안 함), 덮개로는 내장 화면만 끄는 것,
P5는 사용자가 고른 대로다(2026-12-20).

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
