# CoreP4X 試作ファーム v0.1

Arduino-ESP32 3.3.12、M5Unified 0.3.2、M5GFX 0.3.2 を使用。対象は ESP32-P4 rev 3.01以降、16MB、PSRAMあり。初回は脚を外し、駆動電源を切っておく。既存のフラッシュは書き込み前に全容量を保存する。

```sh
arduino-cli core install esp32:esp32@3.3.12
arduino-cli lib install M5Unified@0.3.2 M5GFX@0.3.2
./firmware/build.sh --export-binaries
```

## 画面で試す

起動時は LOCKED。PREVIEW → 1 CYCLE で顔と4個の足のマーカーが動く。STOP で脚上げを中断し、約400 msで接地指令まで進む。RELEASE で初期画面へ戻る。プレビュー中はサーボへの書き込みなし。表示するのは指令の可視化で、実際の足位置ではない。

## 校正と駆動

USB CDC、115200、改行LF、1行1命令。変更はLOCKEDで行う。値は10進整数。

| コマンド | 内容 |
|---|---|
| info / status / scan | 基板・画面情報 / 現在状態 / 0x25の再検出 |
| demo | PREVIEWに入る |
| limits 振幅度 上げ角度 電流上限mA | 1〜15、1〜20、1〜10000。入力可能な上限は機体の安全定格ではない |
| jog CH パルス幅μs | limits設定後、CH 0〜7、1100〜1900。10秒以内に画面のHOLD JOGを長押しすると最大600 ms出力。ホーンを外した単軸から始める |
| axis 軸番号 CH 最小μs 中立μs 最大μs 符号 μs毎度 最大度毎秒 | FL・FR・RL・RR順に振り、上げの2軸ずつ、0始まり。符号は1か-1。個体ごとの値を使う |
| save | 8軸とlimitsを検査してNVSに保存。未保存の変更も現在の起動中は有効 |
| walk 1 / walk 2 / walk 3 | STAND中に要求。画面で10秒以内にCONFIRMを押すまで歩かない |
| stop / off | 接地して保持 / 信号ピンを入力に戻す。後者は姿勢が崩れる可能性あり |
| listen / idle | 表情の切り替え確認 |

実駆動は[試験票](bringup.md)の無負荷試験、独立遮断、電源・電流校正を先に済ませる。全軸の検査が通りUnitを検出するとHOLD ARMが現れる。架台上で中立に合わせ、長押しで全軸の中立を指令。1 CYCLEで1周期。停止は歩行の中断であり、非常時は物理的に駆動電源を遮断する。FAULTは原因を除去し電源を切ってから再起動。

**制約**　初版は単一ループで20 msを目標に制御。I²C断やCPU停止時にUnitが保持する出力はソフトから保証できない。独立遮断回路、重心移動の実測調整、歩行距離の検証は未完。プレビューの角度を校正データには使わない。

## Museの接続経路

[Meta Linux Device SDK](https://github.com/meta/muse-gadget-sdk/tree/main/linux) のカスタムコマンド方式を使用。別のLinux機にSDKを用意し、利用条件と権限を確認してペアリングする。SDKにはホスト上のコマンド実行機能もあるため専用の制限ユーザーを推奨。CoreP4XへのSDK直接移植・音声・アバター同期は未実装。

Linux機でpython3-serialを用意し、muse/bridge.pyを /opt/move-charm/bridge.py に配置。サービスのCHARM_PORTを実際のUSBデバイスに設定（既定 /dev/move-charm）。muse/commands.d のJSON 3点を /etc/musegadget/commands.d/ に置き、サービスを再起動する。charm.status、charm.walk、charm.stopを登録。walkの応答は要求受付のみ。各回の本体確認を必須とし、確定後はローカルで有限周期を実行する。通信断での自動停止・要求IDの照合は未実装。

## ホスト試験

```sh
c++ -std=c++17 tests/motion.cpp -o /tmp/charm-motion && /tmp/charm-motion
c++ -std=c++17 -Itests/fakes tests/controller.cpp -o /tmp/charm-controller && /tmp/charm-controller
python3 tests/bridge.py
python3 tests/serial_loopback.py  # pyserialが必要
```

## 2026-12-26 実機記録

ESP32-P4 rev 3.2、16 MBでビルド・書き込み・ハッシュ照合・再起動済み。USBのinfoでCoreP4X、480×480、タッチ初期化成功、SDA 18 / SCL 16を確認。Unitは0x25で応答。Macからブリッジを直接起動し、PREVIEW中に2周期要求→確認待ち→stopで取消→off→LOCKEDを確認した。実画面の目視、タッチ操作、サーボ通電試験、Linux SDKサービスとMuseアプリの往復は未確認。

## 給電試験と復帰

2026-12-26、外部電源なしのGrove給電でCH0を単独試験。1500 μs指令に対して生の読み返し値は15000で、約1 ms後に解除。別の90度指令ではCoreP4Xがブラウンアウトを検出しUSBが切断された。機械的な移動量と瞬間最大電流は不明。USB復帰後に全CHのモードが0であることを確認した。試験専用コマンドは通常版に含めない。

この機体ではUSB単独で再駆動しない。通常版は起動・scan時に残留出力を入力へ戻して再読し、失敗時はFAULTとする。LOCKEDで `unit` を送るとファーム版、合計電流、CH0〜7のモードを表示する。電流のゼロ付近には負の測定値も観測された。測定値から電源電圧は判断できない。制御基板の電源が失われるとソフトウェア停止は保証できない。
