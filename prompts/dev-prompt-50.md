# 개발 요청 50: 외부에서 바뀐 밝기 감시 (libudev)

## 사용자 요구

- dev-prompt-49의 7번: "감시해야 하지 않아? 외부에서 바끤 밝기란게 뭔소리여?"
- 결정 카드 "외부 밝기 변경 감시에 libudev 의존성을 추가할까요?"에 "libudev 추가 (powerdevil 방식)" 선택 (2026-12-19).

## 무엇을 구현하나

- 내장 화면 백라이트 밝기가 Pane 밖에서 바뀌어도(`brightnessctl` 같은 다른 프로그램, 드라이버가 커널에 알리는 밝기 키) 빠른 설정 패널의 밝기 슬라이더가 따라가게 한다.
- 한계: 커널은 sysfs `brightness`에 쓸 때와 드라이버가 알릴 때만 change 이벤트를 보낸다. 드라이버에 알리지 않고 펌웨어가 직접 바꾸는 경우는 감지하지 못한다(powerdevil도 같다).
- 지금은 데몬의 `BrightnessChanged`가 데몬 자신의 `SetBrightness`, 저장값 복원, DDC 이벤트에서만 나가서, 밖에서 바뀐 백라이트 값은 패널에 반영되지 않는다.

## 구현 계획

1. 설정 데몬에 libudev 의존성 추가(`pkg_check_modules(LIBUDEV libudev)`).
2. 새 클래스 `BacklightMonitor`(별도 파일): powerdevil `UdevQt::Client`처럼 `udev_monitor_new_from_netlink(udev, "udev")`에 `backlight` 서브시스템 필터를 걸고, `udev_monitor_get_fd`를 `QSocketNotifier`로 감시한다. action이 `change`이면 장치의 sysname을 신호로 알린다.
3. `BrightnessService`: 신호의 장치가 지금 쓰는 백라이트이면 sysfs 값을 다시 읽고, 마지막으로 본 값과 다를 때만 `BrightnessChanged(내장 출력)`을 보낸다. powerdevil `BacklightBrightness::onDeviceChanged`도 같은 값이면 무시한다. 데몬이 직접 쓴 값도 커널이 change 이벤트를 보내므로 같은 값 비교로 중복을 막는다.
4. 셸은 이미 `BrightnessChanged`에서 다시 읽으므로 바꾸지 않는다.
5. 외부에서 바뀐 값도 저장한다(결정 카드 "Pane 밖에서 바꾼 밝기도 저장해서 다음에 다시 적용할까요?"에 "저장한다" 선택, 2026-12-19).
6. 검토 서브에이전트 3개 이상, 결정 기록 D48.
