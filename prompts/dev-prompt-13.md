# Development Prompt 13: 앱 아이콘 원래 색상 유지

## 사용자 요청 / What to implement

사용자가 승인한 대로 LauncherPanel.qml의 앱 버튼에 `icon.color: "transparent"`를 적용하여 Qt Quick 기본 틴트를 끄고 원본 아이콘 색상을 유지한다.

## Plan

1. 앱 버튼의 icon 설정에 색상 속성 한 줄을 추가한다.
2. QML 정적 검사와 셸 빌드, diff 검사를 수행한다.

기존 Qt Quick 속성으로 해결하므로 추가 외부 라이브러리는 필요하지 않다.
