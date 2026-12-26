# SwingWand

**English** | [한국어](README.ko.md)

Use your Android phone as a SteamVR controller. No VR headset needed: a virtual headset shows the game on your monitor.

> This is an unofficial personal project. It is not affiliated with HTC, Valve, Samsung Electronics or Beat Games. All names and trademarks belong to their owners.

- `app/`: the phone app. It works out the phone's orientation from the gyroscope and accelerometer and sends it over Wi-Fi (UDP). It does not use the camera or ARCore.
- `driver/`: the SteamVR driver. It registers the phone as a Vive controller and a monitor window as the headset.
- `tools/`: scripts that build and install the driver.
- [`PROTOCOL.md`](PROTOCOL.md): the messages between the phone and the PC.

## Requirements

- An Android phone with Android 10 or later, a gyroscope and an accelerometer. A second phone is optional, for playing with both hands.
- A 64-bit Windows PC with SteamVR installed.
- A network that lets the phone and the PC reach each other. The phone is found automatically when both are on the same router.

## Tested with

- Phones: Galaxy Z Fold5, Galaxy S20 (Android 13)
- PC: one Windows 10 machine, SteamVR 2.19.7

I have played Beat Saber with these two phones, one in each hand. The app does not use anything specific to Galaxy phones, but I have not tried other phones.

## Security

The connection between the phone and the PC is neither encrypted nor authenticated. Another device on the same network could read or fake controller input. I strongly recommend using it only on a home network you trust.

## Install

1. Download the APK and the driver ZIP from the [latest release](https://github.com/zeratool22/swingwand/releases/latest).
2. Open the APK on the phone to install the app. Android may ask you to allow installs from your browser or file manager.
3. Extract the ZIP on the PC. If you have never started SteamVR, start it once. Then close it, open PowerShell in the extracted folder and register the driver:
   `powershell -ExecutionPolicy Bypass -File tools\driver.ps1 install`

You can also [build both yourself](#build).

Registering the driver turns on the virtual headset. If SteamVR already has another headset, the virtual one is meant to stay off, but I have not tested this with a real headset. If they conflict, set `virtualHeadset` to false or unregister the driver.
To unregister, run the command in step 3 with `uninstall` instead of `install`.

## Use

1. Connect the phone and the PC to the same router and open SwingWand on the phone. On other networks, set `phoneAddress` under [Settings](#settings).
2. Start SteamVR on the PC. The phone shows "Connected to PC".
3. Hold the phone with its top edge pointing at the monitor and its screen facing up, then press a volume button. That direction becomes forward.
4. If the direction drifts while you play, repeat step 3. Leaving the phone on a table for at least 1.5 seconds also recalibrates the gyroscope.

Keep the app on the screen while you play. Leaving it disconnects the phone.

To play with both hands, open the app on two phones and switch one of them to the left hand. Set forward on each phone with its own volume button.
If both phones are set to the same hand, the one that connects later takes the other hand.

You can ignore SteamVR's message about Direct Display Mode. The virtual headset only works as a window on the monitor.
The game fills the primary monitor in a single window called "Headset Window". Press Alt+Tab to switch to another window.

I recommend a wrist strap or a grip case so the phone does not fly out of your hand.

## Limitations

- Only the rotation of your hand is measured. Its position is estimated from that rotation and an assumed arm length, so moving your hand without turning it does nothing.
- Your head does not move, so you cannot dodge walls. If the game has a setting to turn them off, I recommend using it.
- The compass is not used, so the left-right direction drifts slowly.

## Settings

Close SteamVR and add a `driver_swingwand` section to `config\steamvr.vrsettings` in your Steam folder (usually `C:\Program Files (x86)\Steam\config\steamvr.vrsettings`).
`driver/resources/settings/default.vrsettings` lists every setting and its default.

| Name | Meaning |
|---|---|
| `reach` | Distance from the center of rotation to the hand (m). Larger values move the hand further for the same rotation. 0 keeps the hand in place |
| `handSide`, `handHeight`, `handForward` | Resting position of the hand (m) |
| `pitchOffset` | Tilts the saber up (degrees) |
| `extraPrediction` | Extra time to predict ahead (seconds) |
| `headHeight` | Eye height (m) |
| `windowWidth`, `windowHeight`, `renderWidth`, `renderHeight`, `displayFrequency` | The virtual headset's display. A window size or refresh rate of 0 follows the primary monitor. If a game runs slowly, lower `renderWidth` and `renderHeight` |
| `viewAngle` | Vertical field of view (degrees). Smaller zooms in, larger shows more |
| `virtualHeadset` | false turns the virtual headset off, for example if it conflicts with a real one |
| `phoneAddress` | The phone's IP address, for when it is not found automatically. Only that one phone is used, so leave this empty to play with two phones |

## Build

- Phone app: needs JDK 17 or later (I build with 21) and Android SDK 36. Point to the SDK folder with the `ANDROID_HOME` environment variable or with `sdk.dir` in `local.properties`, then run
  `./gradlew testDebugUnitTest lintDebug assembleDebug` (`gradlew.bat` in a Windows command prompt).
- Driver: needs the Visual Studio C++ tools and CMake. Run `bash tools/build_driver.sh` in Git Bash. It also runs the unit tests and puts the driver in `dist/swingwand`.

Install the app you built with `adb install app/build/outputs/apk/debug/app-debug.apk`. Register the driver with the command in step 3 of [Install](#install), run from the project folder.
An app you built is signed with a different key, so you have to uninstall the released app first.

## License

The code in this project is under the MIT License. See [`LICENSE`](LICENSE).

## Third-party code

`driver/third_party/openvr/` contains a header from Valve's OpenVR SDK, under the BSD 3-Clause license in the same folder.
