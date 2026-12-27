# Paper Tracker + PowerHub on Steam Frame

[日本語](#日本語) · [English](#english)

## 日本語

Steam Frame上で動くBabble Frame Runtime（BFR）で、Paper TrackerのMouthTrackerをPowerHub経由で使えるようにした非公式forkです。

**このforkの主目的は、私が年末年始を快適に過ごすことです。**

Paper Trackerチームからは、[Steam Frameへの公式対応を進めているとの発表](https://x.com/Tracker_Paper/status/2127691566336934390)がありました。そう遠くないうちに使えるようになると期待しています。公式対応が来たら、私もそちらに乗り換えるつもりです。それまでのつなぎという前提で、使ってみるなり、手元のAIエージェントにこのリポジトリを読ませるなりしてください。

### このforkのインストール

Steam Frameをデスクトップモードに切り替え、Konsoleを開いて次の1行を貼り付けてください。SteamVRが起動中なら再起動するので、先にゲームを終了してください。

```bash
curl -fsSL https://raw.githubusercontent.com/0suu/Babble-Frame-Runtime/V1.4-Release-3/tools/get.sh | bash
```

[このforkの最新リリース](https://github.com/0suu/Babble-Frame-Runtime/releases/latest)をダウンロードし、SHA-256を確認してインストールします。既存のBabbleの設定は引き継ぎ、SteamVRで使用するドライバーをこのforkに切り替えます。以後、Babbleタブの更新先もこのforkになります。

Babbleタブ左上のバージョン番号の後ろに **· Paper Tracker** と表示されれば導入完了です。Project Babbleの公式版に戻すときは、下の [Install](#install) のコマンドを実行してください。

### 接続と画角調整

`MouthTracker ↔ [Face] PowerHub [Headset] ↔ Steam Frame（背面USB-C）`

動作を確認したのは、Face Air 2.0とPowerHub 2.0（ともにFW9）の組み合わせです。

1. Steam FrameのSteamVRダッシュボードで **Babble → Settings → Mouth Tracking → USB Camera** を開きます。
2. 使用中の **Paper_Tracker Face Air 2.0** の右端にある **›** を押し、プレビュー下の **Camera Crop** を選びます。
3. 口を大きく開けたときに、鼻先が青枠の上端近くに、あごの先が下端ぎりぎりに収まるように調整し、**Apply & Save** を押してください。

## English

This unofficial fork of Babble Frame Runtime (BFR) lets you use the Paper Tracker MouthTracker through a PowerHub directly on Steam Frame.

**My main goal with this fork is to enjoy a hassle-free New Year’s break.**

The Paper Tracker team has [announced that it’s working on official Steam Frame support](https://x.com/Tracker_Paper/status/2127691566336934390). I hope it’ll be available soon, and I plan to switch over as soon as it is. In the meantime, feel free to use this fork or point your AI agent at the code. Just keep in mind that it’s a stopgap.

### Install this fork

Switch Steam Frame to Desktop Mode, open Konsole and paste the following line. Close your game first, since the installer restarts SteamVR if it is running.

```bash
curl -fsSL https://raw.githubusercontent.com/0suu/Babble-Frame-Runtime/V1.4-Release-3/tools/get.sh | bash
```

The installer downloads [the latest release of this fork](https://github.com/0suu/Babble-Frame-Runtime/releases/latest), verifies its SHA-256 checksum and switches SteamVR to this driver. It keeps your Babble settings. The Babble tab will also check this fork for updates.

Look for **· Paper Tracker** after the version number at the top left of the Babble tab. To switch back to the official Project Babble release, run the command under [Install](#install) below.

### Connection and camera crop

`MouthTracker ↔ [Face] PowerHub [Headset] ↔ Steam Frame (rear USB-C port)`

I tested this with a Face Air 2.0 and a PowerHub 2.0, both running firmware version 9.

1. On Steam Frame, open **Babble → Settings → Mouth Tracking → USB Camera** in the SteamVR dashboard.
2. Select **›** at the right end of the active **Paper_Tracker Face Air 2.0** row, then select **Camera Crop** below the preview.
3. Open your mouth wide. Adjust the blue box so the tip of your nose is near the top and the bottom of your chin is just inside the lower edge. Select **Apply & Save**.

---

<p align="center"><img src="runtime/resources/icons/bfr_logo_128.png" alt="Babble Frame Runtime" width="128"></p>

# Babble Frame Runtime

Eye and mouth expression tracking that runs on the Steam Frame itself.

Babble Frame Runtime reads the Steam Frame's eye cameras, and a wired Babble face tracker for the mouth, and runs a set of optimized neural networks to output expression values (eye openness, widening, pupil dilation; jaw, lips, cheeks and
tongue), which it sends to VRCFaceTracking on your PC.

It is installed as a SteamVR driver for settings integration. The driver starts the runtime as a separate process and restarts it if it stops,
so a problem in the runtime never affects SteamVR.

## Features

- **Eye expressions:** openness, widen and pupil dilation per eye.
- **Mouth tracking:** 43 blendshapes from a wired Babble face tracker plugged into the headset.
- **Gaze:** each eye's own gaze from the headset's eye service, or SteamVR's combined gaze.
- **Presence:** tracking pauses while the headset is off the head (proximity sensor), and the cameras turn off.
- **SteamVR Settings:** an Expression Tracking section to turn mouth and eye tracking on and off and set the eye
  tracking rate.
- **Outputs:**
  - OSC in the Baballonia format for VRCFaceTracking.
  - A plugin interface for other outputs.
- **Dataset capture:** an optional guided recording app, installed from the overlay's Diagnostics page. 

Work in progress. The mouth and eye models are prototypes; the runtime keeps models swappable so better ones can be
dropped in.

## Install

On the Steam Frame, switch to Desktop Mode, open Konsole and paste:

```
curl -fsSL https://raw.githubusercontent.com/Project-Babble/Babble-Frame-Runtime/main/tools/get.sh | bash
```

It downloads the newest release, checks it against the release's SHA-256 checksum, installs it in your home folder and restarts SteamVR. Its settings are in SteamVR Settings, under Expression Tracking. The Babble tab in the SteamVR dashboard is on after you install, and updates appear there next to the version. To hide the tab, turn off Show App Window.
To uninstall, run `~/.local/share/babble-frame-runtime/uninstall.sh`.

## VRCFT Module

Until further notice, this [VRCFT Module](https://raw.githubusercontent.com/Project-Babble/Babble-Frame-Runtime/refs/heads/main/VRCFaceTracking.Baballonia_v4.0.0.zip) is required 

## Building from source

1. Get the source on a PC and copy it to the headset.
2. Build ExecuTorch once, then build the driver, on the headset.
3. Register the driver with `vrpathreg.sh`, then restart SteamVR.


## Build profiles

`-DBABBLE_PROFILE=release` (what releases ship) builds the USB Babble tracker as the only mouth; it leaves out the
Frame's front-port mouth cameras and their camera arbiter, the visualizer launcher, the camera-stream switch and the
unused models. Every profile has all three outputs: VRCFaceTracking, VRChat Native and Babble OSC. The default, `dev`, builds everything including unfinished features. 
## License

Licensed under the [GNU General Public License v3.0](LICENSE). Third-party code in `third_party/` keeps its own license.
