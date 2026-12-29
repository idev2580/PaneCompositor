# Wayland 바 설명 회귀 검사

`pane-taskbar-focus`와 같은 4개 실행 파일과 Python 모듈(`dbus`, `gi`, `PIL`), `dbus-run-session`, `grim`, `qml6`가 필요하다. Linux에서 실행한다.

```sh
export TMPDIR="$HOME/.cache/pane-input-W"
mkdir -p "$TMPDIR"
b="$TMPDIR/build"
cmake -S . -B "$b" -DBUILD_TESTING=ON
cmake --build "$b" -j1 --target pane-shell pane-focus-input pane-focus-client pane-compositor
python3 shell/tests/wayland_hints/check.py "$b/pane-compositor" "$b/pane-shell" \
    "$b/pane-focus-client" "$b/pane-focus-input" "$TMPDIR/evidence"
```

마지막 인수를 생략하면 실행 후 증거 파일을 삭제한다. 출력 경로를 지정하면 같은 이름의 파일을 덮어쓴다. `check.py`가 사례별로 전용 세션 버스와 headless 컴포지터를 시작하므로 `run.py`를 직접 실행하지 않는다. 종료 코드 77은 의존성 부족으로 미검증이다.

- 상·하 바 각각 1280×720, 같은 크기의 두 번째 출력, 640×480에서 합성 프레임과 `wayland.log`의 실제 레이어 크기·위치·키보드 설정·입력 영역을 대조한다. 작업 표시줄 및 트레이 각각 두 버튼 사이의 네 가지 호버 → 첫 클릭과 트레이 짧은 터치·긴 터치를 검사한다. 활성화 대상은 `focus-events.jsonl`, `tray.log`와 실제 활성화 요청을 함께 확인한다.
- 1280×720 첫·두 번째 출력에서 `pass-*`와 `frozen-*`를 비교한다. 테스트 셸만 잠시 정지해 설명을 그대로 둔 상태에서 아래 클라이언트가 좌클릭을 받는지 `listener.log`로 확인한다. 키 수신 및 포커스 이탈 여부도 검사한다.
- 이미지 검사는 글자 픽셀과 줄바꿈을 검사하며 텍스트 인식은 하지 않는다. 전체 문자열과 모델 상태별 검증은 셸 UI 검사에서 수행한다. 좌표는 44px 바와 기본 배율 기준이다.
