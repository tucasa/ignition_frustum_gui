# ignition_frustum_gui

Gazebo Fortress の GUI 上で、カメラの視野を frustum ワイヤーフレームとして表示する GUI plugin です。

描画は 12 本の cylinder edge でワイヤーフレームを構成し、対象カメラの pose に追従して更新されます。これにより GUI 上から色と線幅を変更できます。

## 前提環境

- Ubuntu 22.04
- Gazebo Fortress
- `ignition-gazebo6`
- `ignition-gui6`
- `ignition-rendering6`
- CMake 3.16 以上
- C++17 対応コンパイラ

このリポジトリは、Fortress の apt パッケージが入っている環境を前提にしています。

## ビルド方法

プロジェクトルートで以下を実行します。

```bash
cmake -S . -B build
cmake --build build -j4
```

テストを実行する場合:

```bash
ctest --test-dir build --output-on-failure
```

ビルドが成功すると、GUI plugin 共有ライブラリは以下に生成されます。

```bash
build/gui_plugins/libCamera_FOVFrustum.so
```

## プラグインの読み込み方法

Gazebo GUI がこの plugin を見つけられるように、ビルド成果物のあるディレクトリを `IGN_GUI_PLUGIN_PATH` に追加します。

```bash
export IGN_GUI_PLUGIN_PATH=$PWD/build/gui_plugins:${IGN_GUI_PLUGIN_PATH}
```

必要なら `plugin.xml` を参照できるように、リポジトリをそのまま保持した状態で使ってください。

## 使い方

この plugin は world ファイルの `<gui>` タグへ埋め込まず、Gazebo GUI から手動追加して使う運用を想定しています。

1. `IGN_GUI_PLUGIN_PATH` を設定する
2. `ign gazebo your_world.sdf` で Gazebo を起動する
3. GUI の plugin メニューから `Camera FOV Frustum` を追加する
4. サイドパネルに表示されたカメラ一覧で、表示したいカメラをチェックする

world ファイル側にこの plugin 用の `<gui>` 設定を書く必要はありません。

## 対象カメラの取得方法

対象カメラは Gazebo サーバーから GUI に渡される ECS 情報を使って自動列挙されます。サイドパネルには world 内の `camera` / `rgbd_camera` sensor が一覧表示されます。

実装上は ECM 上の camera entity を探索し、見つからない場合もクラッシュせず待機します。

## 表示内容

- サイドパネルにカメラ名と topic を表示
- チェックボックスでカメラごとの frustum 表示を ON / OFF
- 各カメラについて `hfov` / `vfov` / `aspect_ratio` / `near` / `far` を表示
- 各カメラについて wireframe の色を変更可能
- 各カメラについて wireframe の幅を変更可能
- `near_clip` / `far_clip` / `hfov` / `vfov` / `aspect_ratio` は可能な範囲で camera の SDF 情報から取得
- `hfov` / `vfov` は度数法で表示
- `frame_convention` は内部で `optical` と `link` を扱い分け

色はプリセットスウォッチから切り替えられます。幅は `- / +` で変更でき、描画側では cylinder の直径として反映されます。

## frame_convention の意味

- `optical`: camera sensor の向きに合わせて描画します
- `link`: link frame 由来のカメラに合わせるため、固定回転を追加します

実際のセンサ軸にズレがある場合は `pose_offset` で微調整してください。

内部的には以下を合成して frustum の姿勢を決めます。

- sensor entity の world pose
- `<camera><pose>` の内部 pose
- `frame_convention` に応じた補正
- `pose_offset`

frustum 幾何は Gazebo camera に合わせて `+X forward` 前提で生成しています。

## 起動例

```bash
export IGN_GUI_PLUGIN_PATH=$PWD/build/gui_plugins:${IGN_GUI_PLUGIN_PATH}
ign gazebo your_world.sdf
```

Gazebo 起動後に GUI メニューから `Camera FOV Frustum` を追加すると、対象カメラに追従する frustum が 3D view に表示されます。

各カメラカードでは次の操作ができます。

- 上部クリック: そのカメラの frustum 表示 ON / OFF
- 色スウォッチ: wireframe 色の変更
- `width` の `- / +`: wireframe 幅の変更

## 確認ポイント

- サイドパネルに world 内のカメラ一覧が表示される
- チェックしたカメラだけ frustum が表示される
- 各カメラカードに FOV / aspect / near / far が表示される
- 色変更が wireframe に反映される
- 幅変更が wireframe に反映される
- frustum が対象カメラ位置に表示される
- frustum がカメラ正面方向へ伸びる
- カメラ移動に追従する
- `camera` と `rgbd_camera` の両方が列挙される

## 実装ファイル

- [src/FrustumGuiPlugin.cc](/home/mujin/src/ignition_frustum_gui/src/FrustumGuiPlugin.cc:1)
- [src/FrustumGeometry.cc](/home/mujin/src/ignition_frustum_gui/src/FrustumGeometry.cc:1)
- [include/frustum_gui_plugin/FrustumGuiPlugin.hh](/home/mujin/src/ignition_frustum_gui/include/frustum_gui_plugin/FrustumGuiPlugin.hh:1)
- [plugin.xml](/home/mujin/src/ignition_frustum_gui/plugin.xml:1)
