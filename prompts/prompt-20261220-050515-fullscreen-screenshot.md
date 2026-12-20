# 전체화면 스크린샷 (요구사항 18번, 묶음 F)

## 사용자 지시 (원문, 2026-12-19, `prompts/dev-prompt-54.md` 18번)

18. 스크린샷 지원 필요. 일단은 전체화면으로만, Print screen이나 기타 커스텀 단축키로 가능하게 할 것

## 이번 작업 범위

- 전체화면 캡처 기능만 만든다.
- 단축키 연결(Print Screen, 커스텀 단축키)은 16번 단축키 커스텀 구조가 나온 뒤에 한다
  (`docs/design/RequirementsPlan.md` 6장 묶음 F). 그때 단축키가 호출할 수 있도록
  컴포지터 D-Bus 메서드로 캡처를 연다.
- 브랜치: qt-f-screenshot 브랜치. 이 작업에서는 qt 브랜치에 합치지 않고, 모든 묶음이 끝난 뒤 한꺼번에 합친다.

## 구현 계획

- 외부 도구: grim(wlroots 계열 표준 캡처 도구). AGENTS.md 규칙대로 사용 여부를 사용자에게
  물었다. 답이 오기 전까지 grim 방식으로 진행한다.
- 컴포지터
  - wlroots 내장 `wlr_screencopy_manager_v1`를 켠다 (grim이 쓰는 화면 복사 프로토콜).
    `xdg-output`은 이미 켜져 있다.
  - 화면 복사는 컴포지터가 직접 띄운 grim만 쓸 수 있게 한다. grim은 socketpair로
    연결하고(`WAYLAND_SOCKET`), 다른 Wayland 클라이언트에는 화면 복사 전역 객체를
    숨긴다(`wl_display_set_global_filter`).
  - D-Bus `org.pane.Compositor.Screenshot` (`/org/pane/Compositor/Screenshot`)에
    `TakeFullScreen() → s` 메서드를 둔다. grim을 실행하고, grim이 끝나면 저장한 파일
    경로로 응답한다. 이미 캡처 중이면 오류로 응답한다.
  - grim 종료는 pidfd로 기다린다 (기존 SIGCHLD 처리와 겹치지 않게).
  - grim이 15초 안에 끝나지 않으면 강제로 끝내고 실패로 응답한다.
- 저장 위치와 이름: KDE Spectacle 기본값을 따른다.
  `<사진 폴더>/Screenshots/Screenshot_<yyyy><MM><dd>_<hh><mm><ss>.png`.
  사진 폴더는 `user-dirs.dirs`의 `XDG_PICTURES_DIR`, 없으면 `~/Pictures`.
  같은 이름 파일이 있으면 `_1`, `_2`…를 붙인다. 파일은 컴포지터가 먼저 빈 파일로
  만들어 이름을 잡아 두고(O_EXCL), grim이 그 파일에 쓴다. 실패하면 그 파일을 지운다.
- 다중 모니터: grim 기본 동작대로 모든 출력을 화면 배치 그대로 한 장에 담는다.
- 확인: 미니PC에서 빌드하고, headless 컴포지터에서 D-Bus로 캡처를 불러 저장된 PNG를 확인한다.
