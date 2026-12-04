# 依頼：Snes9x EX+（emu-ex-plus-alpha）に pitchsafe（音程を変えない速度変更）を入れる

## 対象リポジトリ
- uotamy/emu-ex-plus-alpha（Rakashazi/emu-ex-plus-alpha のフォーク）
- 対象アプリは **Snes9x EX+**（`Snes9x/` ディレクトリ）のみ。他のエミュレータ（GBA.emu 等）には触らないこと。

## やりたいこと（要件）
- 早送り／スロー再生（エミュレーション速度が 1.0 以外）のときに、**音程（ピッチ）を変えずに**音声を時間伸縮して再生したい。現状は EmuFramework の単純リサンプルでピッチが上がってしまう。
- 方式は SoundTouch（WSOLA、LGPL 2.1）によるテンポ変更。既存の別プロジェクト snes9x-pitchsafe で実績のある方式で、詳細は末尾の「参考」に実物コード付きで示す。

## 変更範囲（厳守）
- **それ以外はほとんど変えない。** 変更は原則として次の3点だけ：
  1. `Snes9x/` 内の音声ミックス箇所への SoundTouch 統合と、SoundTouch ソースの追加。
  2. EmuFramework への最小フック1つ（下記「統合設計」参照。これ以外のフレームワーク変更は禁止）。
  3. メニューへの **Pitchsafe ON/OFF トグル追加のみ**（新規画面・新規メニューツリーは作らない）。
- サブモジュールや他アプリのコード、既存の動作（OFF 時は完全に現状どおり）を変えないこと。

## 統合設計（調査済みの事実に基づく。まず自分でも該当箇所を確認すること）
- 音声の合流点は `Snes9x/src/main/Main.cc` の `mixSamples(int samples, EmuAudio *audio)`：
  コアの PCM（int16 ステレオ、`S9xMixSamples` の出力）を `audio->writeFrames(audioBuff, samples / 2)` で書き込んでいる。**ここが統合ポイント。**
- 現在の速度は `Snes9xSystem`（EmuSystem 基底）の **`frameRateMultiplier`** で取得できる（`EmuApp::setRunSpeed` が設定する）。mixSamples は static 関数なので、runFrame 側から渡すか、システム経由で読むよう小さく変更してよい。
- 出力サンプルレートは `Settings.SoundPlaybackRate`（`configAudioRate` で設定される）。SoundTouch の setSampleRate にはこれを使うこと。レートが変わったら SoundTouch を再初期化すること。
- **重要：二重処理の回避。** `EmuFramework/src/EmuAudio.cc` の `writeFrames` は、speedMultiplier != 1 のとき入力フレームを `framesToWrite / speedMultiplier` に単純リサンプルして書き込む（これが現在のピッチ変化の原因）。アプリ側で SoundTouch 伸縮した音声をそのまま渡すと二重に圧縮されてしまう。対策として EmuAudio に最小フックを1つだけ入れる：
  - EmuAudio に「呼び出し側が伸縮済み」を示す bool フラグ（例：`pitchSafeStretchedInput`、デフォルト false）と setter を追加し、true のときは writeFrames 内のリサンプル分岐をスキップして入力をそのまま書き込む。
  - フラグが false のときの動作は現状と完全に同一にすること。Snes9x 側は pitchsafe ON の間だけフラグを true にする。
- 伸縮の要否とテンポ：
  - pitchsafe ON かつ `|frameRateMultiplier - 1.0| > 0.02` のときだけ伸縮する。それ以外は素通し（SoundTouch を経由しない）。
  - テンポは `frameRateMultiplier` をそのまま使う（setTempo(speed)）。クランプ範囲は [0.25, 4.0]。
  - 伸縮モードに入る／出る瞬間は `SoundTouch::clear()` して残響を持ち越さない。
  - SoundTouch への入力は1回分ずつ putSamples し、receiveSamples で取り出せる分をすべて `audio->writeFrames` に書く（出力フレーム数は入力と一致しない前提で実装すること）。
- SoundTouch の設定は末尾「参考」の snes 側実績値をそのまま使う（48kHz 前提の数値は SoundPlaybackRate に読み替える。プリセットは低遅延のゲーム向け：AA filter 有効、QUICKSEEK 有効、SEQUENCE_MS 32 / SEEKWINDOW_MS 12 / OVERLAP_MS 8、setPitchSemiTones(0) でピッチ完全固定、16bit 整数サンプル）。

## メニュー（ON/OFF のみ）
- 既存のオプション機構に倣って bool オプションを1つ追加する：
  - `Snes9x/src/main/options.cc` の CFGKEY パターン（例：CFGKEY_AUDIO_DSP_INTERPOLATION / optionAudioDSPInterpolation）と同じ流儀で、読み書き・デフォルト値を追加。
  - `Snes9x/src/main/EmuMenuViews.cc` の音声（Audio）オプション画面にトグル項目を1つ追加。
  - **デフォルトは ON。**
- 速度そのものは既存の早送り設定・操作をそのまま使う（速度UIの追加・変更はしない）。

## ビルド（GitHub Actions）
- ビルドは GitHub Actions で行う。リポジトリに用意済みの **`.github/workflows/build-snes9x.yml`**（workflow_dispatch、手順は上流CIと同一：NDK r30-beta1、imagine bundle、EmuFramework config のあと `Snes9x/` で `make -f android.mk android-apk CONFIG=Release`）が成功し続けること。ローカルビルド前提の変更はしない。
- アプリのビルドは android.mk 経由で CMake（`Snes9x/CMakeLists.txt`）を使う構成なので、SoundTouch は **Snes9x 側の CMake に静的ライブラリとして追加** すること（imagine / EmuFramework の CMake には入れない）。ソース配置は `Snes9x/src/pitchsafe/` 以下を想定するが、既存構成に合う場所ならよい。
- 変更を push したら Actions の build-snes9x ワークフローを実行し、成功（APK artifact `snes9x-ex-plus-apk` が生成される）まで確認すること。失敗したらログを見て直すこと。

## ライセンス
- SoundTouch は LGPL 2.1。ソースと一緒に LGPL 2.1 のライセンス文と帰属表示を含めること。
- Snes9x コアのライセンス（非商用）や EmuFramework の GPL など、既存のライセンス表記を壊さないこと。

## 進め方
- いきなり実装せず、まず「変更するファイルの一覧と、各ファイルで何をするか」の計画を提示してから着手すること。
- 完了時は、変更ファイル一覧、ON/OFF 時の動作差分、Actions の実行結果（成功可否と artifact）を報告すること。

## 参考：snes9x-pitchsafe の実績コード（このプロンプト内で完結させること）
注意：snes9x-pitchsafe のリポジトリは非公開でアクセスできない。必要な情報は以下にすべて含めたので、外部リポジトリを参照しようとしないこと。SoundTouch のソース自体は公式配布物（LGPL 2.1）から、下記のファイル構成・ビルド設定と同一になるよう配置すること。

### SoundTouch のビルド設定（CMake）
```cmake
set(SOUNDTOUCH_SOURCES
    AAFilter.cpp FIFOSampleBuffer.cpp FIRFilter.cpp InterpolateCubic.cpp
    InterpolateLinear.cpp InterpolateShannon.cpp PeakFinder.cpp
    RateTransposer.cpp SoundTouch.cpp TDStretch.cpp cpu_detect_x86.cpp
)
add_library(soundtouch STATIC ${SOUNDTOUCH_SOURCES})
target_compile_definitions(soundtouch PUBLIC
    SOUNDTOUCH_INTEGER_SAMPLES=1
    SOUNDTOUCH_DISABLE_X86_OPTIMIZATIONS=1
)
# compile options: -O3 -w
```

### 初期化とプリセット（実績値）
```cpp
soundtouch::SoundTouch g_soundTouch;

void initSoundTouch(int sampleRate)
{
    g_soundTouch.clear();
    g_soundTouch.setSampleRate(sampleRate);
    g_soundTouch.setChannels(2);
    g_soundTouch.setPitchSemiTones(0.0);  // ピッチ完全固定
    g_soundTouch.setRate(1.0);
    g_soundTouch.setTempo(1.0);
    applyPreset();
}

// 低遅延・ゲーム向けプリセット
void applyPreset()
{
    g_soundTouch.setSetting(SETTING_USE_AA_FILTER, 1);
    g_soundTouch.setSetting(SETTING_AA_FILTER_LENGTH, 32);
    g_soundTouch.setSetting(SETTING_USE_QUICKSEEK, 1);
    g_soundTouch.setSetting(SETTING_SEQUENCE_MS, 32);
    g_soundTouch.setSetting(SETTING_SEEKWINDOW_MS, 12);
    g_soundTouch.setSetting(SETTING_OVERLAP_MS, 8);
}
```

### 伸縮の判断（実績ロジック）
- 伸縮するのは「pitchsafe ON かつ 速度が 1.0 から 0.02 以上離れている」ときだけ。それ以外は素通し。
- 伸縮モードに入る／出る瞬間に `g_soundTouch.clear()`。
- EX+ では速度は `frameRateMultiplier` が正本なので、テンポはそれをそのまま setTempo に渡してよい（snes 側で使っていた実測ベースの補正は、EX+ の EmuAudio バッファ管理と競合するので入れないこと）。
