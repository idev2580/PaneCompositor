# 화면 설정 저장 형식

- 파일: `$XDG_CONFIG_HOME/pane/display-settings.json`
  (`QStandardPaths::ConfigLocation` 기준. `XDG_CONFIG_HOME`이 없으면
  `~/.config/pane/display-settings.json`)
- 작성·판독 주체: settings-daemon만. application과 컴포지터는 파일을 직접 건드리지 않는다.
- 모니터별 항목은 전부 선택적이다. 없는 항목은 "건드리지 않음"이며, `ApplyOutput` 부분 변경과 같은 의미다.
- 모니터 고유 ID: `mon:<커넥터>|<이름>|<시리얼>`. 이름은 `make + model`, 둘 다 비면
  컴포지터 `description`으로 대체한다. 빈 부분도 허용한다(예: `mon:DP-1||`).
  같은 모니터를 다른 포트에 꽂으면 다른 ID다. EDID가 없는 모니터도 포트별로 구분된다.

## 예시

```json
{
    "version": 2,
    "primary": "mon:HDMI-A-1|ACME X24|12345",
    "monitors": {
        "mon:HDMI-A-1|ACME X24|12345": {
            "width": 2560,
            "height": 1440,
            "refresh": 60000,
            "scale": 1.0,
            "transform": 0,
            "enabled": true,
            "auto_rotate": false,
            "rotation_offset": 270
        },
        "mon:eDP-1|||": {
            "auto_rotate": true
        }
    },
    "inputs": {
        "tap_to_click": true,
        "touchpad_natural_scroll": false,
        "mouse_natural_scroll": false,
        "virtual_keyboard": "/usr/share/applications/org.fcitx.Fcitx5.desktop",
        "osk_mode": "auto",
        "key_remaps": {
            "RALT": "Hangul"
        }
    },
    "shell": {
        "bar_position": "top",
        "bar_monitors": "primary",
        "color_scheme": "dark",
        "main_color": "purple",
        "wallpaper_type": "color",
        "wallpaper_path": "",
        "wallpaper_color": "#17122b",
        "wallpaper_fit": "cover"
    },
    "xwayland": {
        "scale_apps": false
    },
    "brightness": {
        "mon:eDP-1|||": 0.6
    }
}
```

## 필드

| 필드 | 타입 | 의미 |
|---|---|---|
| `version` | 정수 | 스키마 버전. 현재 2 |
| `primary` | 문자열 | 메인 모니터 ID. `""`면 미지정. 구버전 커넥터 이름이 남아 있으면 연결 시 ID로 변환한다 |
| `monitors` | 객체 | 키=모니터 ID, 값=아래 모니터 항목 |
| `outputs` | 객체 | 미마이그레이션 구버전 항목만 보관. 키=커넥터 이름. 해당 커넥터가 연결되면 `monitors`로 옮기고(위치 제외) 삭제한다 |
| `inputs` | 객체 | 전역 입력 정책. `tap_to_click`(불리언, 기본 `true`), `touchpad_natural_scroll`과 `mouse_natural_scroll`(불리언, 기본 `false`), `virtual_keyboard`(문자열, `.desktop` 경로), `osk_mode`(문자열, `"disabled"`/`"auto"`/`"enabled"`/`"pinned"`, 기본 `"auto"`), `key_remaps`(객체, 물리 키코드→XKB 키심 맵) |
| `shell` | 객체 | 전역 셸 정책. `bar_position`, `bar_monitors`, `color_scheme`, `main_color`, `wallpaper_type`(`"color"`/`"image"`), `wallpaper_path`, `wallpaper_color`(`"#rrggbb"`), `wallpaper_fit`(`"cover"`/`"contain"`/`"stretch"`/`"center"`/`"tile"`) |
| `xwayland` | 객체 | X11 앱 정책. `scale_apps`(불리언, 없으면 `false`): 배율이 걸린 화면에서 X11 앱을 키울지. [설계 문서 X4](../design/Xwayland.md) |
| `brightness` | 객체 | 키=모니터 ID, 값=밝기 0.0–1.0. `monitors` 항목이 아닌 별도 섹션이다 (`monitors` 항목은 컴포지터 `ApplyOutput`으로 전달되는데 컴포지터는 모르는 키를 거부한다). [설계 문서 D5](../design/ControlPanel.md) |

모니터 항목 키는 `ApplyOutput` 설정 키와 동일하다(`width`, `height`,
`refresh`, `scale`, `transform`, `enabled` + daemon 전용
`auto_rotate`, `rotation_offset`, `touch`). 단, 화면간 배열관계(`x`, `y`)는 저장하지 않는다.
`touch`는 수동 터치 지정(터치 ID 목록)이며, 키가 없으면 자동이다.
위치는 적용 시점에만 동작하고 재시작·핫플러그 때 복원하지 않는다.
단위·제약은 D-Bus 문서와 같다.

## 동작 규칙

- daemon 시작 시 파일을 읽고, 연결된 모니터의 ID에 해당하는 항목만 적용한다.
- 없는 모니터의 항목은 버리지 않고 보관한다. 나중에 같은 ID가 나타나면(핫플러그) 적용한다.
- 어떤 조합으로 모니터가 연결되더라도 배열관계 외 모든 설정이 ID로 복원된다.
- `transform`은 `auto_rotate`가 꺼진 모니터에만 적용된다. 켜진 모니터의 방향은 센서가 정한다.
