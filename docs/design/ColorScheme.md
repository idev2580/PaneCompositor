# 설계 문서: 색상 Scheme (요구사항 23)

- 관련 요청: `prompts/dev-prompt-54.md` 23번, `prompts/prompt-20261220-051827-color-scheme.md`
- 브랜치: `qt-n-colors`

## 사용자 결정

- 메인 색은 보라와 파랑 두 가지를 모두 남기고, 기본값은 보라 (2026-12-20, "파랑도 남기고 기본값만 보라로").
- 다크와 라이트 둘 다 만든다 (질문 11 답 "둘 다."). 기본값은 다크.
- 셸뿐 아니라 설정앱, 인증 창(polkit), 창 최대화 미리보기에도 같은 색을 적용한다 (결정 카드 "셋 다 적용").

## 구조

- 색의 출처는 `shell/ui/Theme.qml` 하나다. 설정앱과 인증 창의 `ui/Theme.qml`은 이 파일을 가리키는 링크다. QML 파일은 색 값을 직접 쓰지 않고 Theme의 역할 이름(background, surface, text, accent 등)을 쓴다.
- 설정 저장: 데몬 `org.pane.Settings.Shell`의 `color_scheme`("dark"/"light")와 `main_color`("purple"/"blue"). 설정앱 Shell 페이지의 "Color scheme", "Main color"에서 고른다.
- 셸: `ShellSettings.colorScheme/mainColor` → `Main.qml`의 Binding이 `Theme.dark/mainColor`를 바꾼다. 패널 창(`PanelWindow.qml`)은 Basic 스타일의 palette 역할을 전부 Theme에서 채운다.
- 설정앱: `ShellSettingsClient`의 값으로 Theme을 바꾸고, 창 palette(컨트롤용)와 각 페이지의 `Kirigami.Theme` 색(페이지·목록·제목용)을 Theme으로 덮어쓴다.
- 인증 창: `ColorSchemeClient`가 데몬 값을 읽는다. 데몬이 없으면 다크·보라로 뜬다.
- 컴포지터: 데몬이 시작할 때와 메인 색이 바뀔 때 `org.pane.Compositor.Shell.SetMainColor`로 알려 주고, 최대화 미리보기가 그 색으로 그려진다.

## 주의

- palette의 글자색(windowText/text/buttonText)은 색 그룹별(active/inactive/disabled)로 따로 지정한다. 그룹 없이 `palette.text`로 묶어 쓰면 테마가 바뀔 때 모든 그룹을 다시 써서 비활성 글자색이 사라진다.
- QML 속성 이름은 `on` + 대문자로 시작하면 시그널 처리기로 읽힌다. 그래서 메인 색 위 글자색 역할 이름은 `textOnAccent`다.
