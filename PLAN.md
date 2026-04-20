## 1. 目的

Gazebo Fortress 上で動作する GUI plugin を実装し、指定したカメラの視野領域を Frustum のワイヤーフレームとして 3D ビュー上に可視化する。

このプラグインは以下を満たすことを目的とする。

- カメラの位置・姿勢に追従して Frustum を表示する
- near / far / FOV / aspect ratio に基づいて幾何的に正しい Frustum を描画する
- Fortress 標準構成で利用可能であり、FrustumVisual に依存しない
- ROS 非依存でも利用できる
- GUI 上のデバッグ用途として軽量に動作する
- サイドパネルから複数カメラの表示状態を管理できる

## 2. スコープ

### 2.1 対象

- Gazebo Fortress
- GUI plugin
- 3D GUI scene 上での frustum wireframe 描画
- 複数カメラの一覧表示と個別 ON/OFF
- GUI からの色変更と幅変更
- 3D GUI scene 上での表示

### 2.2 非対象

- server-side sensor scene への描画
- 複数カメラ同時表示の高度な管理
- Frustum 内物体のハイライト
- ピクセル単位の投影検証
- RViz 連携
- FrustumVisual 利用
- Gazebo Garden / Harmonic 以降専用 API への依存

## 3. ユースケース

### 3.1 主ユースケース

ユーザーは Gazebo GUI 上で plugin を手動追加し、world 内のカメラ一覧から対象を選んで視野をワイヤーフレームで確認できる。

例

- センサ配置の妥当性確認
- 視野重なり確認
- near / far clip 設定のデバッグ
- optical frame の向き確認
- センサ視野と障害物位置関係の確認
- 複数カメラの表示切替確認
- 各カメラの FOV / clip 設定確認

## 4. 機能要件

### 4.1 プラグイン読込

- プラグインは Gazebo GUI plugin としてロード可能であること
- .so としてビルド可能であること
- IGN_GUI_PLUGIN_PATH または GUI plugin 配置先から読み込めること
- world ファイルへ `<gui>` タグを追記しなくても GUI メニューから手動追加できること
- GUI メニュー表示名は `Camera FOV Frustum` であること

### 4.2 カメラ指定

- 可視化対象カメラを GUI 上で選択可能であること
- world 内の camera sensor を自動列挙できること
- `camera` と `rgbd_camera` を少なくともサポートすること
- 各カメラごとに表示 ON / OFF を切り替えられること
- 各カメラについて camera 名と topic 名を表示できること
- 各カメラについて色と幅を GUI 上から変更できること
- 指定対象が見つからない場合、クラッシュせず無効状態で待機すること
- 対象未検出時はログ出力を行うこと

### 4.3 Frustum パラメータ

- 以下のパラメータを保持できること
  - near clip
  - far clip
  - horizontal FOV または vertical FOV
  - aspect ratio
- 上記は少なくとも以下のいずれかから取得できること
  - プラグイン設定値
  - カメラ SDF 情報
- vertical FOV が入力された場合、内部で描画用寸法に変換できること
- GUI 上で hfov / vfov / aspect ratio / near / far を参照できること
- GUI 上で現在の色と幅を参照・変更できること
- 不正値は reject すること
  - near <= 0
  - far <= near
  - fov <= 0 または fov >= pi
  - aspect <= 0

### 4.4 Frustum 幾何生成

- Frustum は 8 頂点・12 辺のワイヤーフレームとして表現すること
- near 面の4辺、far 面の4辺、両面接続の4辺を描画すること
- 頂点はカメラローカル座標系で算出すること
- カメラ pose を用いて scene 上の正しい姿勢に配置すること
- optical frame の固定回転補正を適用可能であること
- Gazebo camera の forward 軸に合わせて `+X forward` で頂点生成すること

### 4.5 描画

- Frustum の 12 辺を scene 上の edge geometry で表現すること
- 各 edge は色変更を反映できること
- 各 edge は幅変更を反映できること
- 線分姿勢と長さは更新可能であること
- 色・透明度を設定可能であること
- 表示 ON/OFF を切り替え可能であること

### 4.6 更新

- Frustum は GUI の render loop 内で更新すること
- カメラ pose の変化に追従すること
- パラメータが変化した場合は Frustum 形状を再計算すること
- 必要以上に毎フレーム再生成せず、可能な限り既存 edge visual を再利用すること

### 4.7 エラーハンドリング

- scene 未取得時は何もしないこと
- カメラ未取得時は何もしないこと
- edge visual / material 生成失敗時はログを出して機能停止すること
- 異常系でも Gazebo GUI を落とさないこと

## 5. 非機能要件

### 5.1 互換性

- Ubuntu 22.04 + Gazebo Fortress でビルド・動作可能であること
- Fortress の apt パッケージ構成に依存し、追加で Gazebo 本体のソースビルドを要求しないこと
- ignition-rendering6 系 API に収まること

### 5.2 性能

- Frustum 1 個表示時に GUI 操作感へ顕著な悪影響を与えないこと
- 更新処理は軽量であること
- 可能であれば pose 未変更時は頂点再計算を省略すること

### 5.3 安定性

- plugin のロード・アンロードでメモリリークを起こさないこと
- 無効な設定入力時にクラッシュしないこと
- scene の再初期化や GUI 再ロードに対して安全であること

### 5.4 保守性

- camera 解決、幾何計算、描画更新、設定読込を分離すること
- 定数や frame 補正値をハードコードしすぎないこと
- ログは原因特定に十分な情報を持つこと

## 6. 入出力要件

### 6.1 入力

GUI 運用として少なくとも以下を扱えること。

- world 内カメラ一覧の取得
- カメラ名の表示
- topic 名の表示
- チェックボックスによる表示 ON / OFF
- hfov / vfov / aspect ratio / near / far の表示

補助設定として以下を内部で扱えること。

- near_clip
- far_clip
- hfov または vfov
- aspect_ratio
- color
- alpha
- line_width
- frame_convention
- pose_offset

### 6.2 出力

- GUI 3D scene 上に Frustum ワイヤーフレームを描画する
- 状態ログを標準出力または Gazebo ログに出力する

## 7. 座標系要件

- 基本座標系はカメラローカル座標系を使用すること
- forward 軸の定義を明確にすること
- optical frame と link frame の差異を吸収できること
- 必要なら固定回転オフセットを設定できること

推奨:

- 内部実装では Gazebo camera に合わせて「+X forward」を基準に Frustum 頂点を生成
- `worldPose(sensor) * camera.RawPose() * ConventionPoseOffset() * poseOffset` を描画姿勢に使う

## 8. 幾何計算要件

Frustum 頂点は以下の式で算出する。

```
nh = 2 * near * tan(vfov / 2)
nw = nh * aspect
fh = 2 * far * tan(vfov / 2)
fw = fh * aspect
```

または hfov 基準なら、

```
nw = 2 * near * tan(hfov / 2)
nh = nw / aspect
fw = 2 * far * tan(hfov / 2)
fh = fw / aspect
```

要件:

- hfov / vfov のどちらを入力にするか実装内で一意に扱うこと
- 丸め誤差で線分が破綻しないこと
- near, far が極端でも NaN を出さないこと

## 9. GUI 振る舞い要件

- 初回 render 時に scene を探索すること
- scene が有効化されてから描画用 edge visual を生成すること
- 表示は GUI カメラではなく、対象センサカメラに追従すること
- GUI 上でユーザーが視点を動かしても Frustum 自体の pose は変化しないこと
- plugin が無効化されたら描画を消すこと
- GUI サイドパネルにカメラ一覧を表示すること
- ユーザー操作でカメラごとの描画を即時切り替えられること
- ユーザー操作で各カメラの色と幅を即時変更できること
- world ファイル側の `<gui>` 設定がなくても利用できること
- パネル幅変更に追従して横幅いっぱいにレイアウトされること
- パネル内に不要なタイトル行を出さないこと

## 10. ログ要件

少なくとも以下を出力する。

- plugin 読込成功
- scene 取得成功/失敗
- camera 解決成功/失敗
- パラメータ異常
- edge visual / material 生成成功/失敗
- 更新停止理由

ログレベル目安:

- INFO: 初期化成功、対象カメラ名
- WARN: カメラ未検出、scene 未準備
- ERROR: edge visual / material 作成失敗、設定値不正

## 11. テスト要件

### 11.1 単体観点

- near / far / fov / aspect から 8 頂点が正しく計算されること
- 12 辺の接続順が正しいこと
- invalid parameter で reject されること
- frame offset 適用後の姿勢が期待通りであること

### 11.2 結合観点

- Fortress GUI に plugin を手動ロードできること
- サイドパネルにカメラ一覧が表示されること
- チェックした対象カメラが正しい位置へ表示されること
- 対象カメラ移動時に Frustum が追従すること
- チェック解除で Frustum が非表示になること
- GUI 上に hfov / vfov / aspect / near / far が表示されること
- GUI 上の色変更が描画に反映されること
- GUI 上の幅変更が描画に反映されること
- plugin アンロード時に描画が残らないこと

### 11.3 目視確認

- カメラ真正面に Frustum が伸びること
- 横倒し・上下反転がないこと
- far 面が near 面より大きいこと
- 光学軸方向が一致すること

## 12. 受け入れ基準

以下を満たしたら受け入れとする。

- Ubuntu 22.04 + Gazebo Fortress apt 環境でビルド成功
- Gazebo GUI で plugin ロード成功
- GUI メニュー上で `Camera FOV Frustum` として認識される
- 指定カメラの Frustum がワイヤーフレーム表示される
- カメラ移動時に Frustum が追従する
- near / far / FOV / aspect を変えると形状が正しく変化する
- GUI 上の色変更と幅変更が描画へ反映される
- 異常入力やカメラ未検出でも GUI が落ちない
- ROS なしでも単独動作する

## 13. 推奨実装構成

```
frustum_gui_plugin/
├── CMakeLists.txt
├── include/frustum_gui_plugin/FrustumGuiPlugin.hh
├── src/FrustumGuiPlugin.cc
├── src/FrustumGeometry.cc
├── include/frustum_gui_plugin/FrustumGeometry.hh
├── qml/Camera_FOVFrustum.qml
├── qml/Camera_FOVFrustum.qrc
└── plugin.xml
```

責務分離:

- FrustumGuiPlugin: GUI lifecycle, render hook, scene/camera 解決
- FrustumGeometry: 頂点計算、辺リスト生成
- QML: カメラ一覧 UI と表示切替
- plugin.xml: plugin 登録情報
