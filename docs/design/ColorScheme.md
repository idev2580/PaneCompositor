# 설계 문서: 색상 Scheme (요구사항 23)

- 관련 요청: `prompts/dev-prompt-54.md` 23번, `prompts/prompt-20261220-051827-color-scheme.md`
- 브랜치: `qt-n-colors`

## 사용자 결정

- 메인 색은 보라와 파랑 두 가지를 모두 남기고, 기본값은 보라 (2026-12-20, "파랑도 남기고 기본값만 보라로").
- 다크와 라이트 둘 다 만든다 (질문 11 답 "둘 다.").
- 셸뿐 아니라 설정앱, 인증 창(polkit), 창 최대화 미리보기에도 같은 색을 적용한다 (결정 카드 "셋 다 적용").

## 작업자 결정 (사용자가 정하지 않은 것)

- 기본 구성은 다크로 했다. 사용자가 정한 것이 아니라, 바꾸기 전 화면이 어두운 색이었으므로 그대로 둔 것이다.
- 메인 색 위의 흰 글자가 모든 구성에서 4.5:1 이상이 되도록 메인 색을 #7c3aed(보라) / #2563eb(파랑)으로 하고, 마우스를 올리거나 누르면 더 진해진다(검토에서 처음 시안의 #8b5cf6 / #3b82f6이 다크에서 4.23 / 3.68로 모자랐다).

## 구조

- 색의 출처는 `shell/ui/Theme.qml` 하나다. 설정앱과 인증 창의 `ui/Theme.qml`은 이 파일을 가리키는 링크다. QML 파일은 색 값을 직접 쓰지 않고 Theme의 역할 이름(background, surface, text, accent, shadow, scrim 등)을 쓴다.
- 설정 저장: 데몬 `org.pane.Settings.Shell`의 `color_scheme`("dark"/"light")와 `main_color`("purple"/"blue"). 설정앱 Shell 페이지의 "Color scheme", "Main color"에서 고른다.
- 셸: `ShellSettings.colorScheme/mainColor` → `Main.qml`의 Binding이 `Theme.dark/mainColor`를 바꾼다. 패널 창(`PanelWindow.qml`)은 Basic 스타일의 palette 역할을 전부 Theme에서 채운다.
- 설정앱: `ShellSettingsClient`의 값으로 Theme을 바꾸고, 창 palette(컨트롤용)와 각 페이지의 `Kirigami.Theme` 색(페이지·목록·제목용)을 Theme으로 덮어쓴다.
- 인증 창: `ColorSchemeClient`가 데몬 값을 읽는다. 데몬이 없으면 다크·보라로 뜬다.
- 컴포지터: 데몬이 시작할 때, 색 구성·메인 색이 바뀔 때, 컴포지터가 다시 떴을 때 `org.pane.Compositor.Shell.SetColorScheme`·`SetMainColor`로 알려 주고, 최대화 미리보기가 그 색으로 그려진다. 미리보기는 셸 구성과 상관없이 밝거나 어두운 앱 창 위에 놓이므로, 테두리는 두 구성 모두 메인 색의 중간 톤(#8b5cf6 / #3b82f6, 불투명, 흰 창과 거의 검은 창 양쪽에 3:1 이상)이고, 안쪽의 옅은 색만 구성을 따른다.

## 주의

- `palette.highlight`의 뜻이 앱마다 다르다.
  - 셸(Basic 스타일): 키보드 포커스 색이다. 버튼·슬라이더 손잡이의 테두리이고, 납작한 버튼(Clear All 등)과 도구 버튼은 포커스를 글자색으로만 보여 주므로 글자색과 달라야 한다. 그래서 메인 색의 밝은/진한 톤(accentText)이다. 메인 색 바탕의 토글(Wi-Fi, Bluetooth, Auto Rotate)은 자기 highlight를 Theme.focusRing으로, 눌림 색(mid)을 accentPressed로 바꾼다.
  - 인증 창: 납작한 버튼이 없으므로 Theme.focusRing.
  - 입력칸은 둘 다 선택 색을 직접(메인 색 + textOnAccent) 지정한다. highlight 위 highlightedText는 읽을 수 없는 조합이라, 새 입력칸도 반드시 지정해야 한다.
  - 설정앱(기본 스타일, Kirigami): 선택된 목록 줄의 배경이라 Theme.accent다. Kirigami의 포커스 색은 Theme.focusRing.
- 포커스 테두리(focusRing)는 글자색이다. 배경, 버튼 면, 메인 색 어디서든 3:1 이상이다. 포커스를 받은 앱 타일은 더 진한 마우스 올림·눌림 색 대신 메인 색을 유지한다(진한 색 위에서는 라이트에서 테두리가 안 보인다).
- 슬라이더 채움은 라이트에서 메인 색, 다크에서 밝은 톤(accentText)이다. 다크에서는 메인 색이 어두운 홈과 너무 비슷하다.

- palette의 글자색(windowText/text/buttonText)은 색 그룹별(active/inactive/disabled)로 따로 지정한다. 그룹 없이 `palette.text`로 묶어 쓰면 테마가 바뀔 때 모든 그룹을 다시 써서 비활성 글자색이 사라진다.
- QML 속성 이름은 `on` + 대문자로 시작하면 시그널 처리기로 읽힌다. 그래서 메인 색 위 글자색 역할 이름은 `textOnAccent`다.
