# SwingWand

[English](README.md) | **한국어**

안드로이드 폰을 SteamVR 컨트롤러로 쓰는 프로그램. VR 헤드셋 없이 모니터로 볼 수 있도록 가상 헤드셋도 함께 제공한다.

> HTC, Valve, 삼성전자, Beat Games와 관계없는 비공식 개인 프로젝트다. 언급한 이름과 상표는 각 소유자의 것이다.

- `app/` — 폰 앱. 자이로와 가속도계로 자세를 계산해 Wi-Fi(UDP)로 보낸다. 카메라와 ARCore는 쓰지 않는다.
- `driver/` — SteamVR 드라이버. 폰을 Vive 컨트롤러로, 모니터 창을 헤드셋으로 등록한다.
- `tools/` — 드라이버 빌드와 설치 스크립트.
- [`PROTOCOL.ko.md`](PROTOCOL.ko.md) — 폰과 PC 사이의 통신 규격.

## 필요한 것

- Android 10 이상이고 자이로 센서와 가속도계가 있는 안드로이드 폰. 양손으로 하려면 한 대 더 있으면 된다(선택).
- SteamVR이 설치된 64비트 Windows PC.
- 폰과 PC가 서로 통신할 수 있는 네트워크. 같은 공유기에 연결돼 있으면 폰을 자동으로 찾는다.

## 확인한 환경

- 폰: 갤럭시 Z 폴드5, 갤럭시 S20(Android 13)
- PC: Windows 10 한 대, SteamVR 2.19.7

두 폰을 양손으로 써서 비트세이버를 플레이해 봤다. 갤럭시 전용 기능은 쓰지 않지만, 다른 폰에서는 시험하지 않았다.

## 보안

폰과 PC 사이의 통신에는 암호화도 인증도 없다. 같은 네트워크의 다른 기기가 조작 신호를 엿보거나 흉내 낼 수 있다. 믿을 수 있는 집 네트워크에서만 쓰기를 강하게 권장한다.

## 설치

1. [최신 릴리즈](https://github.com/zeratool22/swingwand/releases/latest)에서 APK와 드라이버 ZIP을 내려받는다.
2. 폰에서 APK를 열어 앱을 설치한다. 브라우저나 파일 앱의 앱 설치를 허용하라는 안내가 나올 수 있다.
3. PC에서 ZIP의 압축을 푼다. SteamVR을 켠 적이 없다면 한 번 켠다. SteamVR을 끄고, 압축을 푼 폴더에서 PowerShell을 열어 드라이버를 등록한다:
   `powershell -ExecutionPolicy Bypass -File tools\driver.ps1 install`

[직접 빌드](#빌드)해도 된다.

드라이버를 등록하면 가상 헤드셋이 켜진다. SteamVR에 다른 헤드셋이 이미 있으면 가상 헤드셋은 꺼지도록 만들었지만, 실제 헤드셋으로 시험하지는 않았다. 서로 충돌하면 `virtualHeadset`을 false로 바꾸거나 등록을 해제한다.
해제는 3번 명령에서 `install`을 `uninstall`로 바꿔 실행한다.

## 사용법

1. 폰과 PC를 같은 공유기에 연결하고 폰에서 SwingWand를 연다. 다른 네트워크에서는 [설정](#설정)의 `phoneAddress`에 폰의 주소를 적는다.
2. PC에서 SteamVR을 켠다. 폰 화면이 "PC 연결됨"으로 바뀐다.
3. 폰 윗모서리가 모니터를, 화면이 위를 향하게 들고 볼륨 버튼을 누른다. 그 방향이 정면이 된다.
4. 게임 중 방향이 틀어지면 3번을 다시 한다. 폰을 책상에 1.5초 이상 두면 자이로 영점도 다시 잡는다.

쓰는 동안 폰에 앱 화면을 계속 띄워 둬야 한다. 앱을 나가면 연결이 끊긴다.

양손으로 쓰려면 폰 두 대에서 앱을 열고 한쪽을 왼손으로 바꾼다. 정면은 폰마다 볼륨 버튼으로 따로 맞춘다.
두 폰이 같은 손으로 설정돼 있으면 나중에 연결된 폰이 반대쪽 손을 맡는다.

SteamVR의 "직접 디스플레이 모드" 안내는 무시해도 된다. 가상 헤드셋은 모니터 창으로만 동작한다.
게임 화면은 "Headset Window"라는 창 하나로 주 모니터를 꽉 채워 나온다.
다른 창으로 갈 때는 Alt+Tab을 쓴다.

폰이 손에서 날아가지 않도록 손목 스트랩이나 그립 케이스를 권장한다.

## 한계

- 손의 회전만 측정한다. 위치는 팔 길이를 가정해 회전에서 계산하므로, 회전 없이 손만 옮기면 움직이지 않는다.
- 머리가 움직이지 않으므로 벽을 피할 수 없다. 게임에 벽을 끄는 설정이 있으면 끄기를 권장한다.
- 나침반을 쓰지 않으므로 좌우 방향이 천천히 틀어진다.

## 설정

SteamVR을 끄고 Steam 설치 폴더의 `config\steamvr.vrsettings`(보통 `C:\Program Files (x86)\Steam\config\steamvr.vrsettings`)에 `driver_swingwand` 항목을 넣어 바꾼다.
전체 목록과 기본값은 `driver/resources/settings/default.vrsettings`에 있다.

| 이름 | 의미 |
|---|---|
| `reach` | 회전 중심에서 손까지의 거리(m). 크면 같은 회전에 손이 더 많이 움직인다. 0이면 손 위치 고정 |
| `handSide`, `handHeight`, `handForward` | 손의 기본 위치(m) |
| `pitchOffset` | 세이버를 위로 기울이는 각도(도) |
| `extraPrediction` | 추가로 앞서 예측할 시간(초) |
| `headHeight` | 눈높이(m) |
| `windowWidth`, `windowHeight`, `renderWidth`, `renderHeight`, `displayFrequency` | 가상 헤드셋 화면. 창 크기와 주사율이 0이면 주 모니터에 맞춘다. 게임이 버거우면 `renderWidth`와 `renderHeight`를 낮춘다 |
| `viewAngle` | 화면의 세로 시야각(도). 작으면 확대되고, 크면 더 넓게 보인다 |
| `virtualHeadset` | false면 가상 헤드셋을 끈다. 실제 헤드셋과 충돌할 때 쓴다 |
| `phoneAddress` | 자동으로 못 찾을 때 폰의 IP 주소. 적으면 그 폰 한 대만 쓰므로, 두 대로 할 때는 비워 둔다 |

## 빌드

- 폰 앱: JDK 17 이상(21로 빌드해 봤다)과 Android SDK 36이 필요하다. SDK 위치는 `ANDROID_HOME` 환경 변수나 `local.properties`의 `sdk.dir`로 알려 준다.
  `./gradlew testDebugUnitTest lintDebug assembleDebug` (Windows 명령 창에서는 `gradlew.bat`)
- 드라이버: Visual Studio의 C++ 도구와 CMake가 필요하다. Git Bash에서 `bash tools/build_driver.sh`를 실행하면 단위 시험까지 하고 `dist/swingwand`에 만든다.

직접 빌드한 앱은 `adb install app/build/outputs/apk/debug/app-debug.apk`로 설치한다. 드라이버는 프로젝트 폴더에서 [설치](#설치) 3번의 명령으로 등록한다.
직접 빌드한 앱은 서명 키가 다르므로 릴리즈로 받은 앱을 먼저 지워야 한다.

## 라이선스

이 프로젝트의 코드는 MIT 라이선스를 따른다. 전문은 `LICENSE`에 있다.

## 외부 코드

`driver/third_party/openvr/`는 Valve의 OpenVR SDK 헤더이며, 같은 폴더의 `LICENSE`(BSD 3-Clause)를 따른다.
