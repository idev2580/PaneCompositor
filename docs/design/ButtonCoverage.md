# 버튼 전수 검사

> **버튼 호버 전수 검사는 유지하되 평소에는 실행하지 않는다.** 전체 확인이 꼭 필요하거나 명시적으로 요청받은 경우에만 실행한다. 실제 호버와 긴 터치 대기 시간을 포함해 `pane-button-coverage` 하나만으로도 약 한 시간이 걸린다.
>
> **필터 없는 `ctest`도 전수 검사를 실행한다.** 여섯 UI 모듈을 갖춘 테스트 빌드에서는 `pane-button-coverage`뿐 아니라 `pane-shell-ui`와 `pane-settings-navigation`도 각각 긴 입력 검사를 포함한다. `pane-button-coverage` 하나만 제외해도 셸·설정의 전수 검사는 남는다.

[입력 설계](20261229-input-01-A.md)의 제품 QML 선언과 실제 입력 검사 행을 함께 확인한다. [검사기](../../common/tests/button_coverage.py)와 [기준표](../../common/tests/button_inventory.json)는 작업 디렉터리에 의존하지 않는다. Python 3.8 이상 표준 라이브러리와 같은 체크아웃에서 빌드한 Qt Test 실행 파일을 쓴다.

## 평소에는 변경한 부분만 확인

저장소 루트에서 선언과 테스트 연결만 확인하려면 `python3 -B common/tests/button_coverage.py --static`을 사용한다. UI 실행 파일이 필요 없다. 실제 입력은 아래처럼 **함수와 데이터 태그를 함께 지정**해 필요한 한 행만 실행한다. `b`는 해당 테스트를 빌드한 디렉터리로 맞춘다.

```sh
b="$HOME/.cache/pane-button-check/build"
QT_QUICK_BACKEND=software QML_DISABLE_DISK_CACHE=1 \
    "$b/pane-shell-ui-test" -platform offscreen -input "$PWD/shell/tests/tst_shell.qml" \
    ShellInteractions::test_shellHover:tray.normal
QT_QUICK_BACKEND=software QML_DISABLE_DISK_CACHE=1 \
    "$b/pane-settings-navigation-test" -platform offscreen -input "$PWD/settings-application/tests/tst_navigation.qml" \
    SettingsNavigation::test_firstClick:network.disconnect-bottom-delayed
```

그 밖의 CTest를 실행하면서 긴 세 검사를 제외하려면 `ctest --test-dir "$b" -j1 --output-on-failure -E '^pane-(button-coverage|shell-ui|settings-navigation)$'`를 사용한다. 이 명령은 셸·설정의 짧은 사례도 함께 제외한다.

## 전수 확인이 필요한 경우에만 수동 실행

저장소 루트에서 다음과 같이 빌드한다. 캐시나 실행 파일은 소스 트리 밖에 둔다.

```sh
export TMPDIR="$HOME/.cache/pane-button-check"
mkdir -p "$TMPDIR"
b="$TMPDIR/build"
cmake -S . -B "$b" -G Ninja -DBUILD_TESTING=ON
cmake --build "$b" -j1 --target pane-lockscreen-ui-test pane-osk-layout-test \
    pane-polkit-dialog-test pane-portal-consent-dialog-test \
    pane-settings-navigation-test pane-shell-ui-test
ctest --test-dir "$b" -j1 --no-tests=error --output-on-failure -R '^pane-button-coverage$'
```

`python3 -B common/tests/button_mutations.py --build-dir "$b"`는 임시 복사본에서 지정한 사례만 검사한다.

전수 검사만 직접 실행하려면 `python3 -B common/tests/button_coverage.py --build-dir "$b"`를 사용한다. 명령줄 빌드 경로를 생략하면 `PANE_BUTTON_BUILD_DIR`, 그 다음 저장소의 `build/`를 사용한다. `--static`은 실행 파일 없이 소스 대조만 한다. `--list`는 제품 선언 후보만 출력한다. 둘 다 실행 검증의 대안이 아니다. 전수 검사는 실제 호버·홀드 시간을 기다리므로 약 한 시간이 걸릴 수 있다. 실행 중에는 테스트 소스와 빌드를 교체하지 않는다. 복사본을 빌드한 경우 특히 C++ 단언의 `Loc` 경로가 맞도록 그 복사본의 검사기를 실행한다.

## 판정과 변경 방법

1. `sources`는 `*/ui` 아래 제품의 버튼·파생 타입·인라인 컴포넌트·delegate·대화상자·메뉴·직접 입력 영역·접근성 버튼을 기록한다. 생성물, 프롬프트 사본, 설정에서 셸로 연결한 심볼릭 링크의 중복은 제외한다. 선언 ID는 `파일명.타입.같은타입의순번`이다. 파일 안에서 같은 타입의 앞쪽에 새 항목을 넣으면 뒤 ID와 `runtime` 연결도 검토한다. `objectName`, `id`, 역할, 이름 없는 버튼의 고정 문구 등도 대조한다. `--list`로 기준표를 무조건 덮어쓰지 않는다.
2. `runtime`은 실제 테스트 파일 → 함수명 → 선언 ID → 검사에 필요한 선택자와 연산이다. `+`로 묶은 함수는 모두 필요하다. `data:`는 데이터 제공 함수에서 쓰는 값, `hint:`는 [독립 기대값](../../common/tests/hover_expectations.json)의 상태 ID다. 소스에 선언만 있거나 검사표에만 남은 경우 모두 실패한다. 제품 버튼이나 반복 모델을 바꿀 때 테스트에서 실제 대상을 찾아 입력과 결과를 확인한 다음 이 연결과 `branches`의 독립 행 목록을 갱신한다.
3. [실행 검사](../../common/tests/button_runtime.py)는 [Qt Test `-v2`](https://doc.qt.io/qt-6/qtest-overview.html#qt-test-command-line-arguments)로 각 행의 `QVERIFY`·`QCOMPARE` 실행 위치를 수집한다. `branches`와 호버 기대값에서 미리 정한 행별로 **결과 단언 위치와 최소 실행 횟수**, 정확히 한 번의 `PASS`를 요구한다. 예를 들어 OSK 키마다 즉시·지연 마우스 각 5회, 우클릭 1회, 긴 터치와 짧은 터치 해제 전후 4회의 동작 단언을 요구한다. 트레이는 `menuOnly × hasMenu` 네 조합 각각 다섯 입력과 메뉴/직접 호출 결과를 구분한다. 단언 문구나 분기를 바꾸면 위치를 찾는 조건도 검토한다. 단순 줄 번호 변경은 허용한다.
4. [변이 검사](../../common/tests/button_mutations.py)는 임시 복사본에서 접근성 역할·액션 추가/삭제, 검사 첫 줄 반환, 긴 터치 제거, 성공하는 호버 행 하나만 남기는 변경을 거부하는지 확인한다. 모니터를 길게 누른 채 이동한 뒤의 단언 삭제와 드래그 직전 반환도 각각 검출한다. 제품·테스트 원본은 변경하지 않는다.

`test_monitorDrag`는 넓은 화면과 좁은 화면 모두에서 긴 터치가 확정된 뒤 이동해도 우클릭만 한 번 발생하는지, 취소한 드래그는 원래 위치로 돌아오는지 확인한다. 이어서 마우스와 터치 드래그가 각각 한 번씩 설정에 반영되고, 별도 탭만 모니터를 선택하는지 대조한다.

설정과 셸의 첫 클릭은 중앙과 네 가장자리에서 즉시·지연 입력을 각각 확인한다. 셸 호버의 지연 중앙 클릭은 `test_shellHover`가 담당한다. 설정의 콤보 선택과 트레이 하위 메뉴도 별도 실행 행으로 대조한다. 여섯 UI 실행 파일을 모두 구성하지 않은 빌드에는 `pane-button-coverage-static`만 등록된다.

설정의 `test_firstClick`은 171개 대상 × 10조건 = 1710행이다. 이와 별도로 `test_comboEdges`는 콤보 41개 × 10조건 = 410행에서 선택지 154개 × 10조건 = 1540회를 검사한다. `branches.settingsComboChoices`에는 콤보별 선택지 수를 기록한다. 행별로 선택 결과와 `ButtonEffects.js`의 클라이언트 호출 단언이 각각 이 수와 정확히 일치해야 한다. `test_comboChoices`는 터치와 마우스를 모두 사용하므로 두 배다. 선택지를 바꾸면 이 기준표도 검토한다. 좁은 대화상자 20행, 설명 교체 5행과 숨김 13행도 별도로 대조한다.

## 실행 증거와 한계

전수 CTest 한 개에서 잠금 74, OSK 76, 인증 6, 포털 15, 설정 2544, 셸 1369행을 대조한다. 총 4084행은 초기화·정리나 행 내부의 반복을 별도로 세지 않은 값이다.

- 설정의 지연 첫 클릭은 설명이 있는 경우 `showHint`의 대상·렌더링 완료·본문·픽셀·버튼 위치·화면 경계 및 다른 조작 영역과 겹치지 않는다는 단언을 요구한다. 상태 변경 준비 중 두 번 표시한 경우 지연 클릭 직전까지 총 세 번이어야 한다. 설명이 없는 경우 표시되지 않았다는 단언을 요구한다.
- 셸은 설명 표시마다 원본 대상·본문과 모든 페이지를 이어 붙인 결과를 대조한다. 각 페이지의 렌더링·표시·보호 영역 유지·비가림·글자 픽셀 검사 위치를 해당 페이지 구간에서 확인한다. 표시하지 않는 상태의 지연 검사와 클릭 후 숨김을 구분한다. 넘치는 작업 표시줄은 양 끝의 실제 노출 목록을 UI 테스트가 비교하며 지연 행은 활성화 검사 횟수만큼 설명을 요구한다.
- 셸 전원 프로필 3개(마지막 Performance 포함), 숨김 네트워크 보안 4개, 음량 장치 1개와 밝기 장치 2개는 마우스·탭 및 첫 클릭 위치/시점별로 선택 결과 단언 횟수를 정확히 대조한다. 런처 닫기 영역은 우클릭 후 오른쪽 동작 1회, 긴 터치 후 누적 2회와 열림 유지, 이후 좌클릭 또는 탭으로 닫힘을 검사한다.
- Bluetooth는 연결·짝지음(미연결)·미짝지음 각각 우클릭과 긴 터치, 총 6행이다. 메뉴 열림은 앞 두 상태에서 1회, 미짝지음에서는 0회다. `contextRequested` 1회와 기본 클릭·장치 요청 0회를 대조하며 긴 터치는 해제 전후 모두 요구한다. 기존 `pair`, `connect`, `disconnect`, `forget` 입력 행도 유지한다.
- 변이 검사는 정상 복사본부터 실행한 후 설정의 지연 표시 생략, 셸의 비가림 단언 삭제, 전원 프로필 마지막 선택 생략, 닫기 영역 긴 터치 삭제, 연결된 기기에서만 메뉴를 막는 제품 변경을 각각 거부해야 한다. 마지막 두 변이는 해당 Qt 단언에서 실패해야 하며 단순 실행 오류로 통과할 수 없다.

검사기는 Qt Test가 보고한 단언 위치·횟수와 행 결과를 확인한다. 픽셀 판독, 사각형 계산, 모델별 실제 인덱스와 기대값의 비교는 UI 테스트가 수행한다. 같은 단언을 같은 횟수로 잘못된 대상에 반복하거나 단언 자체의 의미를 바꾸는 모든 변경을 독립적으로 판별하지는 않는다. 이 검사는 범용 QML/JavaScript/C++ 파서가 아니다. 새로운 복합 컨트롤이나 입력 경로를 도입하면 수집기와 행 검증을 함께 확장한다. 등록된 UI 전체 검사에서 키보드, 취소와 화면 전환 등 추가 동작도 실행한다. 오프스크린 결과는 실제 Wayland의 포커스·다중 출력 배치·표시창 입력 통과나 컴포지터 제목 표시줄의 증거가 아니다.
