# 화면 설정 저장 형식

- 파일: `$XDG_CONFIG_HOME/pane/display-settings.json`
  (`QStandardPaths::ConfigLocation` 기준. `XDG_CONFIG_HOME`이 없으면
  `~/.config/pane/display-settings.json`)
- 작성·판독 주체: settings-daemon만. application과 컴포지터는 파일을 직접 건드리지 않는다.
- 출력별 항목은 전부 선택적이다. 없는 항목은 "건드리지 않음"이며, `ApplyOutput` 부분 변경과 같은 의미다.

## 예시

```json
{
    "version": 1,
    "primary": "HDMI-A-1",
    "outputs": {
        "HDMI-A-1": {
            "width": 2560,
            "height": 1440,
            "refresh": 60000,
            "scale": 1.0,
            "transform": 0,
            "x": 1920,
            "y": 0,
            "enabled": true,
            "auto_rotate": false
        },
        "eDP-1": {
            "x": 0,
            "y": 0,
            "auto_rotate": true
        }
    }
}
```

## 필드

| 필드 | 타입 | 의미 |
|---|---|---|
| `version` | 정수 | 스키마 버전. 현재 1 |
| `primary` | 문자열 | 메인 화면 이름. `""`면 미지정 |
| `outputs` | 객체 | 키=커넥터 이름, 값=아래 출력 항목 |

출력 항목 키는 `ApplyOutput` 설정 키와 동일하다(`width`, `height`,
`refresh`, `scale`, `transform`, `x`, `y`, `enabled` + daemon 전용
`auto_rotate`). 단위·제약도 D-Bus 문서와 같다.

## 동작 규칙

- daemon 시작 시 파일을 읽고, 연결된 출력에 해당하는 항목만 적용한다.
- 없는 출력의 항목은 버리지 않고 보관한다. 나중에 같은 이름이 나타나면(핫플러그) 적용한다.
- `transform`은 `auto_rotate`가 꺼진 출력에만 적용된다. 켜진 출력의 방향은 센서가 정한다.
