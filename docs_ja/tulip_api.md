# Tulip Creative Computer API

ここでは、現在の [Tulip](../README.md) が備えている API を確認できます。

# 現在の API

**注意**: このページは、_main_ ブランチの最新コミット時点の API を表しています。Tulip ハードウェア向けのビルド（`tulip.upgrade()`）や macOS 版 Tulip Desktop のビルドは、これらの変更に追いついていない場合があります。[Tulip Web](https://tulip.computer/run) は常に _main_ ブランチと同期しているはずです。なお、M5Stack Tab5 については、このページは _dev_tab5_ ブランチの最新コミット時点のものです。

![Tulip](https://raw.githubusercontent.com/shorepine/tulipcc/main/docs/pics/tulip4.png)

## 全般

[Tulip](../README.md) は起動するとすぐ Python のプロンプトに入り、システムとのやり取りはすべてそこで行われます。コードやファイルを置く自分専用の場所として `/user` があり、システムのサンプルやプログラムは `/sys` に置かれています。（Tulip Desktop や Web では、`sys` フォルダは起動位置から見た `../sys` です。）

Tulip 内蔵のエディタで自分の Python プログラムを作って実行することも、Tulip の REPL プロンプトでリアルタイムに実験することもできます。

```python
# ファイルシステムを操作します。
# 使えるもの: ls, head, cat, newfile, cp, mv, rm, pwd, cd, mkdir, rmdir
ls
mkdir('directory')
cd('directory')

# REPL の画面と書式をクリアします
clear

# Tulip の起動時に何かを実行したい場合は boot.py に追加します
edit("boot.py")

# ファームウェアは wifi 経由で無線アップグレードできます
tulip.upgrade()

# スクリーンショットを撮ってディスクに保存します。画面が一瞬暗くなります
# ファイル名を指定しない場合は Tulip World にアップロードします（wifi が必要）
tulip.screenshot("screenshot.png")
tulip.screenshot()

# screenshot には x,y,w,h を渡して画面の一部だけを撮ることもできます
tulip.screenshot("middle.png", x=400,y=200,w=200,h=200)

# 現在の CPU 使用率を返します（Python コード、サウンド、一部の表示など CPU タスクに費やした時間の割合）
usage = tulip.cpu() # tulip.cpu(1) にすると、接続中の UART により詳しい内容を表示します

ms = tulip.ticks_ms() # 起点からの経過ミリ秒を返します。Arduino の millis() 相当

ms = tulip.amy_ticks_ms() # オーディオエンジンの起動からのミリ秒を返します

board = tulip.board() # ボードの種類を返します。例: "TDECK"、"N16R8" など
```

## スクリプト・パッケージ・スクリーンを使う／作る

Tulip では、自分で作ったプログラムや [Tulip World](#tulip-world) からダウンロードしたプログラムなど、いろいろな種類のプログラムを実行できます。単純な Python スクリプトやモジュールから、マルチタスクと UI を備えた全画面「アプリ」までさまざまです。これらのアプリは Tulip 上のエディタで編集・作成でき、他の人が使えるように Tulip World にアップロードできます。

カレントディレクトリの Python スクリプトは `execfile` で実行できます。

```python
>>> execfile("hello.py")
Hello world
```

Python のライブラリを作り、カレントディレクトリから `import` することもできます。

```python
>>> import my_library
>>> my_library.do_something()
Doing it
```

## Tulip のパッケージ

複数のファイル（グラフィックス、サウンド、複数の Python ファイル）に依存するプログラムを作る場合は、Tulip のパッケージを作るとよいでしょう。パッケージとは、単にファイルを入れたフォルダです。

```
rabbit_game/
... rabbit_game.py # メインのスクリプトはパッケージと同じ名前にします
... extra.py # 他の Python ファイルはここに入れられます
... rabbit_pic.png
... rabbit_pic1.png
... rabbit_sample.wav
```

メインの Python スクリプトはパッケージ名と同じでなければなりません。このスクリプトでは、使うものに応じて `tulip` や `amy` などを明示的に `import` する必要があります。あとは、そのフォルダがあるディレクトリから `run('rabbit_game')` すれば、あなたやユーザーがパッケージを起動できます。終了時にはパッケージの後始末が行われます。

デフォルトでは、パッケージはインポートされます（たとえば `import rabbit_game`）。`rabbit_game.py` にインポート時に走るコードがあれば、それが実行されます。`def run(app):` メソッドがあれば、ユーザーが切り替えたり終了したりできる `UIScreen` の全画面ウィンドウが作られます。

ゲームのようなサンプルをいくつか同梱しています。ぜひ見てみてください。
 * [`bunny_bounce`](https://github.com/shorepine/tulipcc/blob/main/tulip/fs/tulip/ex/bunny_bounce/bunny_bounce.py)
 * [`planet_boing`](https://github.com/shorepine/tulipcc/blob/main/tulip/fs/tulip/ex/planet_boing/planet_boing.py)
 * [`parallax`](https://github.com/shorepine/tulipcc/blob/main/tulip/fs/tulip/ex/parallax.py)
 * [`starfall`](https://github.com/MinoruInachi/tulipcc/blob/dev_tab5/tulip/fs/tulip/ex/starfall.py) - 70 年代後半風の固定画面シューティング。すべて BG プレーンに描画されています
 * [`geoglyph`](https://github.com/MinoruInachi/tulipcc/blob/dev_tab5/tulip/fs/tulip/ex/geoglyph.py) - 80 年代前半風の縦スクロールシューティング。空中と地上の標的を別々の武器で撃ちます。地形は BG プレーンのハードウェアスクロールです
 * [`solitaire`](https://github.com/MinoruInachi/tulipcc/blob/dev_tab5/tulip/fs/tulip/ex/solitaire.py) - クロンダイク（ソリティア）。カードは指でドラッグできます（タップ操作も可）。盤面は画面サイズに合わせて組み立てられます

Tulip World BBS は、パッケージを tar ファイルとしてアップロード／ダウンロードできます。`world.upload('package', username)` や `world.download('package')` を使ってください。

`/sys/ex` にもいくつか例を置いてあります。`run('app')` すると、カレントフォルダと `/sys/ex` フォルダの両方を探します。


### アプリ

パッケージを他のアプリと並行して動かし、終了ボタンとアプリ切り替えボタンのあるタスクバーを表示したい場合は、`UIScreen` を実装したパッケージにする必要があります。`UIScreen` の API は[後述](#uiscreen)しますが、いちばん簡単な例は次のとおりです。

```python
# 切り替え可能な自分のプログラム、program.py
def run(app):
    # アプリのセットアップ
    app.present() # 準備できたのでアプリを表示
```

これを `program` というパッケージに入れておけば、`run('program')` を呼んだときにアプリが起動し、タスクバーが表示されます。マルチタスクのアプリはセットアップ（`run` 関数）の後すぐに戻る必要があり、データやユーザー入力の処理はコールバックに任せます。必要になりそうなコールバックはひととおり用意しています。キーボード入力、MIDI 入力、音楽シーケンサのティック、タッチ入力などです。`UIScreen` は「アクティブ化」（アプリへの切り替えや初回実行）、「非アクティブ化」（アプリからの切り替え）、終了時のコールバックも設定します。

`UIScreen` を `game` として設定すると（`def run(app):` の中で `app.present()` の前に `app.game = True` を設定）、スプライトと BG のクリアや、キー入力を全画面ウィンドウだけに届けることなどを自動で処理します。

`game` ではタスクバーを隠すこともできます（`app.hide_task_bar=True`）。その場合ユーザーは、切り替えと終了に `control-Tab` と `control-Q` を使うことを知っておく必要があります。

`UIScreen` アプリの UI には LVGL / `tulip.UIX` のクラスを使ってください。そうすれば切り替え時に UI が自動的に表示・非表示されます。これは特に Tulip CC ハードウェアで重要で、UI 切り替えの描画が音楽やその他の時間にシビアなコールバックを妨げないようにしています。UI に他の Tulip 描画コマンドを使うこともできますが、アプリから切り替わるときに BG（多くの場合 TFB も）がクリアされる点に注意してください。その場合は activate コールバックで再描画する必要があります。`game` モードが有効なら、`deactivate` コールバックが BG とスプライトレイヤをクリアしてくれます。

REPL 自身も（特別な）マルチタスクアプリとして扱われ、常にリストの先頭にあり、終了できません。

アプリの切り替えはキーボードの `control-tab`、終了は `control-Q` で行えます。

マルチタスクアプリの例をいくつか同梱しています。ぜひご覧ください。
 * [`juno6`](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/juno6.py)
 * [`wordpad`](https://github.com/shorepine/tulipcc/blob/main/tulip/fs/tulip/ex/wordpad.py)
 * [`worldui`](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/worldui.py)
 * [`drums`](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/drums.py)
 * [`voices`](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/voices.py)

Tulip 上では、これらは編集可能な形で `my_X` という名前で見つかります（たとえば `/sys/ex/my_drums.py`）。これでドラムマシンを編集できます。オリジナルは読み取り専用で常に Tulip に焼き込まれているので、壊れる心配はありません。

`UIScreen` のチュートリアルは[音楽チュートリアル](music.md)を参照してください。

## Tulip World

まだ本当に初期段階ですが、Tulip には **TULIP ~ WORLD** というネイティブのチャット＆ファイル共有 BBS があり、他の Tulip オーナーと交流できます。最新のメッセージやファイルを取得したり、自分でメッセージやファイルを送ったりできます。

`run('worldui')` で試せます。まず `world.username="my_name"` を実行してユーザー名を決めるとよいでしょう。

下層の Tulip World API を直接呼ぶこともできます。


```python
# Tulip Web では world_web を使ってください
if(tulip.board()=="WEB"):
    import world_web as world
else:
    import world

messages = world.messages(n=500, mtype='files') # 最新のファイル一覧を返します（重複除去はしません）
messages = world.messages(n=100, mtype='text') # 最新のチャットメッセージ一覧を返します

# Tulip web では messages の出力を代入できません。
# 表示以外のことをしたい場合は、自分の done コールバックを使ってください:
world.messages(n=25, done=do_something)

# メッセージやファイルを投稿するときはユーザー名を設定します。最短 1 文字、最長 10 文字
world.post_message("hello!!") # Tulip World にメッセージを送ります。ユーザー名が必要で、未設定なら入力を求められます。

world.upload(filename,  description) # Tulip World にファイルをアップロードします。ユーザー名が必要。description は任意（25 文字）
world.upload(folder, description) # フォルダをパッケージ化して Tulip World にアップロードします
world.download(filename) # Tulip World に filename という名前の最新ファイルがあればダウンロードします
world.download(filename, username) # 指定ユーザーの filename という最新ファイルがあればダウンロードします
world.download(package_name) # パッケージをダウンロードして展開します

world.ls() # 最近のユニークなファイル名／ユーザー名を一覧表示します
world.ls(100) # 件数（最新順）は任意指定

# AMYboard World: amyboard.com で共有されたスケッチは Tulip でも動きます。
# download() は最新の sketch.py を user/current/ に取得し、AMYboard 流に開始します。
# つまりシンセをリセットし、スケッチの保存済みノブ状態を適用し、その loop() を
# シーケンサにスケジュールします。CV の入出力呼び出しは Tulip では何もしません。
# I2C アクセサリ（OLED ディスプレイ、ロータリーエンコーダ）は動作します。
world.amyboard.download(sketch_name) # 例: world.amyboard.download("eno_ambient")
world.amyboard.download(sketch_name, username) # 特定ユーザーの最新版
world.amyboard.download(sketch_name, username, start=False) # ダウンロードのみで実行しない
world.amyboard.ls() # 最近の AMYboard World スケッチを一覧表示します

import amyboard
amyboard.stop_sketch() # 実行中スケッチの loop() を停止します
```

重要な注意: Tulip World は [Tulip/AMY/Alles の Discord](https://discord.gg/TzBFkUb8pG) 上で動くボットがホストしています。システムの悪用があった場合はキーを失効させます。Tulip World をより安定した楽しい場にするための協力をぜひお願いします。


## Tulip のエディタ

Tulip には pico/nano をベースにしたテキストエディタが付属しています。シンタックスハイライト、検索、保存／名前を付けて保存に対応しています。

```python
# 指定したファイル名で Tulip のエディタを開きます。
# Control-X で保存。ファイル名がなければ入力を求められます。
# Control-O は名前を付けて保存。新しいファイル名に書き出します
# Control-W で検索
# Control-R は現在のバッファに読み込むファイル名を尋ねます
# Control-A / Control-E で行頭／行末へ移動
edit("game.py")
edit() # ファイル名なし
```

画面幅より長い行は、右にはみ出さずに次の行へ折り返して表示されます。右端の折り返し
矢印（↵）はその行が次の行へ続いていること、左端の矢印（↳）はその行が前の行の続き
であることを表します。上下キーは画面上の 1 行ずつ移動するので折り返した行の中も辿れます。Control-A
と Control-E は折り返しに関係なく行全体の先頭・末尾へ移動します。ステータスバーの
桁数は画面上の位置ではなく、その行の中での桁数です。


## ユーザーインターフェース

自分のユーザーインターフェースを作れるように [LVGL 9](https://lvgl.io) を同梱しています。LVGL は Tulip のような制約の多いハードウェア向けに最適化されています。シンプルな Python コマンドで見栄えのよい UI を作れます。単に `import lvgl` してウィジェットを自分で組めば、LVGL を直接使うこともできます。着想を得るには [LVGL のサンプルページ](https://docs.lvgl.io/8.3/examples.html)を参照してください。（本稿執筆時点で、LVGL の Python サンプルは私たちが使うバージョン（9.0.0）には移植されていませんが、ほとんどは動くはずです。）

ユーザーインターフェースは、マルチタスク対応の Tulip パッケージである `UIScreen` の中で組むのが最良です。`UIScreen` が、アプリ上への要素の配置とマルチタスクの扱いを引き受けてくれます。

ボタン、スライダー、チェックボックス、1 行テキスト入力といった LVGL のより単純な用途には、`UICheckbox`、`UIButton`、`UISlider`、`UIText`、`UILabel` といったラッパークラスを用意しています。これらは完全に Python で実装されているので、自作 UI のヒントとして [`ui.py`](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/ui.py) を参照してください。[`buttons.py`](https://github.com/shorepine/tulipcc/blob/main/tulip/fs/tulip/ex/buttons.py) の例や、`/sys/ex` にある [`drums`](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/drums.py)、[`juno6`](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/juno6.py)、[`wordpad`](https://github.com/shorepine/tulipcc/blob/main/tulip/fs/tulip/ex/wordpad.py) といった、より完成度の高い例も参考になります。

<a id="uiscreen"></a>
### UIScreen

マルチタスクに対応した Tulip のアプリは `UIScreen` と呼ばれ、UI 要素の追加やアプリ間の切り替えの機能をまとめています。Tulip のパッケージは、メインの Python ファイルにある `run(screen)` を呼ぼうとします。それが存在する場合、`run(screen)` 関数はすぐに終了し、各種のコールバックに制御を渡すことが期待されます。これにより複数のアプリを同時に動かせます。シーケンサや MIDI のコールバックを共有する音楽アプリでは特に有用です。

パッケージ内の `app.py` に `def run(screen):` 関数があれば、`run(app)` したときにデフォルトで `UIScreen` が作られます。その `UIScreen` オブジェクトが `screen` に渡されます。このオブジェクトをアプリのグローバルな状態として扱えるほか、アプリの各種パラメータを読み書きできます。

```python
def run(screen):
    # 以下はすべてデフォルト値です:
    screen.bg_color = 0 # 画面 BG の Tulip カラー
    screen.keep_tfb = False # アプリ実行中に TFB を隠すかどうか
    screen.offset_y = 100 # デフォルトでは、タスクバーの余地を残すため画面は 0,100 から「始まり」ます
    screen.activate_callback = None # アプリ起動時と、アプリに切り替わったときに呼ばれます
    screen.deactivate_callback = None # アプリから切り替わったときに呼ばれます
    screen.quit_callback = None # 終了ボタンが押されたときに呼ばれます。なお終了時は deactivate_callback が先に呼ばれます
    screen.handle_keyboard = False # キーボード入力を受け付ける UI 部品を設置する場合

    screen.group.set_style_text_font(lv.font_tulip_11,0) # 必要ならアプリ全体のデフォルトフォントを設定します

    # screen.add() で UIElement オブジェクトを追加して UI を組み立てます
    screen.add(tulip.UILabel("hello there"), x=500,y=100)
    # LVGL のアラインメントを使って、直前に追加したオブジェクトを基準に配置できます
    # アラインメントの一覧は https://docs.lvgl.io/master/widgets/obj.html を参照
    screen.add(tulip.UILabel("under that one"), direction=lv.ALIGN.BOTTOM_MID)
    # 準備ができたら次を実行します
    screen.present()

def quit(screen):
    # quit コールバックには screen オブジェクトが渡されます。これを使って後始末します
def activate(screen):
    # 明示的に再描画したいものがあればここで行います。add() で追加した LVGL 部品は自動的に表示されます
```

Tulip の `UIScreen` アプリは、ループで待ったり `sleep` を呼んだりしてはいけません。処理はすべてコールバックに任せます。たとえばドラムマシンは、次の音を鳴らすためにシーケンサのコールバックを待ちます。エディタアプリは次のキー入力をキーボードのコールバックに頼ります。こうすることで Tulip は複数のプログラムを同時に実行できます。

`UIScreen` を使ったより複雑な UI の例をいくつか挙げます。
 * [`juno6`](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/juno6.py)
 * [`drums`](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/drums.py)
 * [`voices`](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/voices.py)
 * [`loopstudio`](https://github.com/MinoruInachi/tulipcc/blob/dev_tab5/tulip/fs/tulip/ex/loopstudio/loopstudio.py) - FL Studio Mobile 風のパターン型ワークステーション。Tab5 向けに作られています
 * [`kanplay`](https://github.com/MinoruInachi/tulipcc/blob/dev_tab5/tulip/fs/tulip/ex/kanplay/kanplay.py) - KANTAN Play にならった、指 1 本で弾けるコード楽器

これらを Tulip 上で編集したい場合は、`/sys/ex/my_drums.py` のように `/sys/ex/my_X.py` にある編集可能版を使ってください。

実行中のマルチタスクアプリは `tulip.running_apps` で確認できます。これはアプリ名をキーとする dict です。実行中アプリのパラメータを設定・参照できます。`tulip.repl_screen` は常に REPL の UIScreen を返します。`tulip.app('drums')` のようにしてプログラムからアプリを切り替えられます。現在実行中の UIScreen は `tulip.current_uiscreen()` です。

```python
>>> tulip.running_apps['voices'].piano_y
320

>>> tulip.repl_screen.bg_color
9
```



### その他のインターフェース要素

`tulip.keyboard()` でタッチキーボードを呼び出せます。キーボードアイコンをタップすると閉じますし、もう一度 `tulip.keyboard()` を実行しても消せます。

入力先はキーボードフォーカスのある LVGL のテキストフィールドです。フィールドをタップして移ればフォーカスに追随するので、キーボードをつながずにタッチだけでフォームを埋められます。フォーカスのあるフィールドがないときは従来どおりコンソールに送ります（REPL がこの場合です）。引数にフィールドを渡すと最初からそこへ入力できます。キーボードを開くボタンを押した時点でフォーカスはそのボタンに移っているので、自前のキーボードボタンを持つアプリは対象のフィールドを明示してください。

よく使う操作のためのランチャーを起動時に用意しています。右下の小さな灰色のアイコンから開けます。

LVGL のフォントには、デフォルトの [LVGL `montserrat` フォント](https://docs.lvgl.io/master/details/main-modules/font.html)（例: `font=lv.font_montserrat_12`）か、内蔵の Tulip BG フォント（例: `font=lv.tulip_font_13`）が使えます。

```python
tulip.keyboard() # ソフトキーボードの開閉
tulip.keyboard(field) # LVGL のテキストエリアに入力する状態で開く
tulip.launcher() # ランチャーの開閉

# LVGL の呼び出しを直接使ってもかまいません。強力なライブラリで、多くの機能とカスタマイズ性があり、すべて Python から使えます。
import lvgl as lv

# tulip.lv_scr は起動時のベース画面で、LVGL のベース画面として使えます。
calendar = lv.calendar(lv.current_screen())
calendar.set_pos(500,100)

# tulip.UIX クラスを使って、単純な UI 要素をアプリに追加できます。

# UISlider: スライダーを描画
# bar_color - バー全体の色。2 色使う場合は設定済み部分の色
# unset_bar_color - バーの未設定側の色。None なら全体が 1 色になります
# handle_v_pad, h_pad -- バーの上下 / 左右に何ピクセルはみ出すか
# handle_radius - 0 で四角
screen.add(tulip.UISlider(val=0, w=None, h=None, bar_color=None, unset_bar_color=None, 
    handle_color=None, handle_radius=None, handle_v_pad=None, handle_h_pad=None, callback=None))

# UIButton: テキスト付きの押しボタン
screen.add(tulip.UIbutton(text=None, w=None, h=None, bg_color=None, fg_color=None, 
    font=None, radius=None, callback=None))

# UILabel: テキスト
screen.add(tulip.UILabel(text="", fg_color=None, w=None, font=None))

# UIText: テキスト入力
screen.add(tulip.UIText(text=None, placeholder=None, w=None, h=None, 
    bg_color=None, fg_color=None, font=None, one_line=True, callback=None))

# UICheckbox
# 任意でチェックボックスの隣にラベルを描画できます
screen.add(tulip.UICheckbox(text=None, val=False, bg_color=None, fg_color=None, callback=None))
```

`UIX` クラスの使い方は [`buttons.py`](https://github.com/shorepine/tulipcc/blob/main/tulip/fs/tulip/ex/buttons.py) の例を参照してください。

### タブ付き UI

`TabView` クラスを使えば、`UIScreen` の中にタブ付き UI を組めます。要素を追加できる小さな `UIScreen` のように振る舞います。

```python
def run(screen):
    # UIScreen の左側に、3 つのタブを持つ TabView を作ります
    tabview = ui.TabView(screen, ["tab1", "tab2", "tab3"], size=80,  position = lv.DIR.LEFT)
    # 任意の UIElement を作ります
    bpm_slider = tulip.UISlider(tulip.seq_bpm()/2.4, w=300, h=25, 
        callback=bpm_change, bar_color=123, handle_color=23)
    # 目的のタブに追加します。API は UIScreen.add() と同じです
    tabview.add("tab2", bpm_slider, x=300,y=200)
    screen.present()
```

## 入力

Tulip は USB キーボード入力、USB マウス入力、タッチ入力に対応しています。また、ソフトウェアのオンスクリーンキーボードや、Tulip CC では I2C 接続のキーボードやジョイスティックにも対応します。Tulip Desktop と Tulip Web では、マウスクリックがタッチ点として扱われ、コンピュータのキーボードが使えます。

CoreP4X では、M5Stack [Faces Bottom3](https://docs.m5stack.com/ja/products/sku/A168) に挿した [Faces Keyboard3](https://docs.m5stack.com/ja/faces/Faces_Keyboard3) パネルが、何も import せずに内蔵キーボードのように使えます。パネルに Ctrl キーはないので、代わりに `Alt` を押したままにします。`Alt`+`c` で実行中のプログラムを止め、`Alt`+`Space` で日本語入力を切り替えます。矢印キーは `Fn` レイヤにあり（`Fn` に続けて `K`・`M`・`N`・`$` で上・下・左・右）、Tab（`Z`）、Home（`X`）、End（`C`）、Page Up（`V`）、Page Down（`B`）も同じです。パネルは押下しか通知しないため、押しっぱなしでのリピートはなく、`tulip.keys()` にも現れません。

（おそらくハブ経由で）USB マウスを Tulip に接続している場合、デフォルトでマウスポインタが表示され、クリックはタッチダウンとして扱われます。

```python
# 矢印キー、Z、X、A、S、Q、W、Enter、' から、ジョイスティック風の押下状態のマスクを返します
tulip.joyk()

# ジョイスティックの押下を判定します。UP, DOWN, LEFT, RIGHT, X, Y, A, B, SELECT, START, R1, L1 を試してください
if(tulip.joyk() & tulip.Joy.UP):
    print("up")

# 現在押されているキーボードのスキャンコード（最大 6 個）と、修飾キーのマスク（ctrl、shift など）を返します
(modifiers, scan0, scan1... scan5) = tulip.keys()

# キーの ASCII コードを取得します
(char, scan, modifier) = tulip.key_wait() # キー入力を待ち、スキャンコードと修飾キーも返します
ch = tulip.key() # 即座に戻ります。何も押されていなければ -1 を返します

# プログラム内でキーコードをスキャンする場合、キーが下位の python プロセスに送られないよう
# 「キースキャン」モードをオンにしたくなるかもしれません
tulip.key_scan(1)
tulip.key_scan(0) # 戻すのを忘れないでください。さもないと REPL に入力できなくなります

# キーボードのキーをリマップする必要がある場合（デフォルトは US 配列）
tulip.remap()  # 対話式。boot.py に書き出すこともできます
tulip.key_remap(scan_code, modifier, target_cp437_code)

# キーボードのコールバックを登録することもできます。他と共存する全画面アプリで便利です
# キーボードのコールバックは同時に 1 つしか動かせません
tulip.keyboard_callback(key)
def key(k):
    print("got key: %d" % (key))

tulip.keyboard_callback() # コールバックを解除します

# Tab5 内蔵キーボードのインジケータ LED の明るさ、0-100（Tab5 のみ）
tulip.keyboard_brightness(5)
tulip.keyboard_brightness()  # 現在の設定を返します

# 直近のタッチパネル座標を、最大 3 本指まで返します
(x0, y0, x1, y1, x2, y2) = tulip.touch()

# 必要ならタッチスクリーンのキャリブレーションを変更します（Tulip CC のみ）
# 値の決定には ex/calibrate.py を実行してください
tulip.touch_delta(-20, 0, 0.8) # x に -20、y に 0、y スケール 0.8
tulip.touch_delta() # 現在の delta を返します

# 生のタッチイベントを受け取るコールバックを設定します。指／マウスが離れたとき up == 1 になります
def touch_callback(up):
    t = tulip.touch()
    print("up %d points x1 %d y1 %d" % (up, t[0], t[1]))

tulip.touch_callback(cb)
```

### 日本語入力（IME）

`ime` は日本語入力です。ローマ字を入れて、かな・漢字が出ます。日本語コンソール
フォントを必要とするので、それを持つボード（Tab5・Tulip Desktop・Tulip Web）にあり、
ESP32-S3 のボードにはありません。`boot.py` に次を書きます。

```python
import ime
ime.start()
```

キーボードを IME に渡す/戻すキーは 4 つあります。どのキーボードでも実際に押せるものが
1 つはあるようにするためです: **変換**、**かな**、**`Ctrl-Space`**、**`Ctrl-\`**。

`Ctrl-Space` は他の日本語入力でも使われている定番で、どのキーボードでも独立した
2 キーです。`Ctrl-\` はそうではありません。Tab5 純正の 70 キーキーボードでは
バックスラッシュが Sym レイヤにあり、Ctrl を同時に押せません。変換・かなは JIS
キーボードで空いており（以前は何も返していませんでした）、入力切り替えこそが
そのキーの意味です。

画面上のソフトウェアキーボードでは `Ctrl` に続けてスペースを、Ctrl キーのない
M5Stack CardKB では `Fn` に続けて `Space` を押します。

半角/全角キーは US キーボードのバッククォートと同じ位置なので既定では触りません。
使いたい場合は自分で割り当ててください。

```python
tulip.key_remap(0x35, 0, 0x1c)   # 半角/全角キー（JIS の位置）
```

4 つのどれも押せないキーボードでは、実際に何が送られているかを調べて割り当てます。

```python
ime.keytest()        # キーを押すと コード / モディファイア / スキャンコード が出ます
ime.toggle(<code>)   # そのキーをトグルにします
ime.keytest(False)   # 終了
```

`ime.start()` は軽い処理で、トグルキーを有効にするだけです。辞書は IME を最初に
オンにしたときに読み込まれます（約 2 秒、1 回だけ）。

IME がキーボードを持っている間はカーソルがオレンジになるので、次のキーがどちらの
言語になるか打つ前に分かります。コンソール・エディタ・フォーカスされた LVGL の
テキストエリアのいずれでも同じです。打った文字は行に直接入らず、コンソール
最下行の変換ストリップに出ます。確定した文字列だけがエディタ・LVGL のテキストエリア・
REPL に届きます。ストリップは入力中だけ出ます。単語と単語の間は最下行がコンソールに
戻り、IME がキーボードを持ったままであることはカーソルの色が示します。

| キー | 読みの入力中 | 文節が変換された状態 |
|---|---|---|
| `a`-`z` | ローマ字。確定した分がかなになります | 確定して新しい読みを開始 |
| space | 辞書にある最長の読みを変換 | 次の候補 |
| ↑ / ↓ | — | 前 / 次の候補 |
| → | — | この文節を確定し、残りを変換 |
| ← | — | 文節を 1 かな分縮める |
| return | 読みをそのまま確定 | 候補を確定 |
| backspace | かなを 1 文字削除 | 未変換の読みに戻す |
| escape | 入力中のものを破棄 | 未変換の読みに戻す |
| `Ctrl-I`（= tab） | 読み全体をカタカナに | この文節をカタカナに |
| `Ctrl-U` | 読み全体をひらがなに | この文節をひらがなに |
| `,` `.` `-` `[` `]` `/` | 、 。 ー 「 」 ・ になります | |
| `A`-`Z`、数字 | 確定してそのまま通します | 確定してそのまま通します |

`nn` は ん ではありません。な行を続けられない文字の前の `n` が ん になります。
つまり `kanji` は かんじ、`konnichiwa` は こんにちわ です。`n'` が明示的な 1 つの ん で、
ほんや（`hon'ya`。`honya` は ほにゃ）もこれで打ちます。

変換は文全体ではなく文節単位です。形態素解析器は載っていないので、space は
現在位置から辞書にある最長の読みを変換し、→ で残りに進みます。
`にほんごにゅうりょく` + space + → + return で 日本語入力 になります。

`Ctrl-I` と `Ctrl-U` は MS-IME・ATOK・mozc の F7 / F6 で、`Ctrl-` の綴りもそこから
来ています（Tab5 のキーボードにはファンクション行がありません）。辞書を見ずに読み
全体を変換するのが要点です。space は辞書に「ある」最長の読みを変換するので
`aisukuri-mu` + space は 愛すくりーむ ですが、`aisukuri-mu` + `Ctrl-I` は
アイスクリーム になります。tab がこの意味になるのは入力中だけで、何も入力して
いなければ通常の tab です。半角カナはありません（コンソールフォントに半角カタカナが
無いため）。英数キーも無く、大文字と IME オフがその役目です。

カタカナとひらがなは space で送れる最後の 2 候補でもありますが、そちらは辞書が
一致した文節の分だけです。単語全体は上のキーを使ってください。

```python
ime.start()                  # トグルを有効化。辞書は初回オン時まで読みません
ime.start(True)              # 先に辞書を読み込む（約 2 秒）
ime.stop()                   # 無効化。キーボードは通常に戻ります
ime.target(my_textarea)      # 確定文字列の宛先を推測させず明示します
ime.target(None)             # 推測に戻す（LVGL のフォーカス → エディタ → REPL）
ime.toggle()                 # オン/オフを切り替えるキーコード
ime.toggle(code)             # 別のキーに変更
ime.keytest()                # 各キーが送るコードを表示（上のコードを調べる用）
tulip.ime()                  # いま IME がキーボードを持っているか
```

辞書は `/sys/ime/jdic.z` で、見出し語 59073 語。Google mozc の OSS 辞書
（BSD-3-Clause、語彙は IPAdic）から `tulip/shared/gen_jdict.py` が生成します。
定番の SKK-JISYO は GPL なので使っていません。辞書が無くてもかな入力は動きます。

<a id="i2c--grove--mabee"></a>
## I2C / Grove / Mabee

Tulip のハードウェアには側面に I2C ポートがあり、さまざまな入出力デバイスを接続できます。現在サポートしているのは次のとおりです。

 - [Mabee DAC（最大 10V）](https://www.makerfabs.com/mabee-dac-gp8413.html) - `import mabeedac; mabeedac.set(volts, channel)` を使います。サウンドのドキュメントにある CV 制御の節も参照してください
 - [ADC（最大 12V）](https://shop.m5stack.com/products/adc-i2c-unit-v1-1-ads1100?variant=44321440399617) - `import m5adc; m5adc.get()` を使います
 - [DAC（1 チャンネル、最大 3.3V）](https://shop.m5stack.com/products/dac-unit) - `import m5dac; m5dac.set(volts)` を使います
 - [DAC2（2 チャンネル、最大 10V）](https://shop.m5stack.com/products/dac-2-i2c-unit-gp8413) - `import m5dac2; m5dac.set2(volts, channel)` を使います
 - [CardKB キーボード](https://shop.m5stack.com/products/cardkb-mini-keyboard-programmable-unit-v1-1-mega8a) - `import m5cardkb` を使うと、cardKB が自動的に Tulip のキーボードになります。起動時から使うには `boot.py` に入れてください。
 - [8 エンコーダのノブ](https://shop.m5stack.com/products/8-encoder-unit-stm32f030) - `import m5_8encoder` を使います。詳しくは [m5_8encoder.py](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/m5_8encoder.py) を参照してください
 - [8 アングルのノブ](https://shop.m5stack.com/products/8-angle-unit-with-potentiometer) - `import m58angle; m58angle.get(ch)` を使います
 - [Digiclock 7 セグメント時計](https://shop.m5stack.com/products/red-7-segment-digit-clock-unit) - `import m5digiclock; m5digiclock.set('ABCD')` を使います
 - [ジョイスティック](https://shop.m5stack.com/products/i2c-joystick-unit-v1-1-mega8a) - `import m5joy; m5joy.get()` を使います
 - [Extend GPIO](https://shop.m5stack.com/products/official-extend-serial-i-o-unit) - `import m5extend; m5extend.write_pin(pin, val); m5extend.read_pin(pin)` を使います

## ネットワーク

Tulip CC は Wi-Fi ネットワークに接続でき、Python 標準の requests ライブラリで TCP と UDP にアクセスできます。URL からデータを取得するための便利な関数もいくつか用意しています。

```python
# wifi ネットワークに接続します（Tulip Desktop と Web では不要）
tulip.wifi("ssid", "password")

# 接続と同時に Wi-Fi の規制ドメインを設定します。デフォルトの "01"（world safe
# mode）ではチャンネル 12〜14 が閉じたままなので、そこにいる AP は（日本のルータ
# ではよくあります）国コードを指定するまで見えません。（現状は Tab5 のみ）
tulip.wifi("ssid", "password", country="JP")

# 規制ドメインだけを読み書きします。Wi-Fi が起動している必要があるので、
# tulip.wifi() を呼んだ後で使います。第 2 引数に False を渡すと、AP のビーコンに
# 上書きさせずに国コードを固定します。
tulip.wifi_country()      # -> "JP"
tulip.wifi_country("JP")

# Wi-Fi の代わりに有線の Ethernet ポートを使います（CoreP4X のみ）。DHCP を待って
# IP アドレスを返し、ケーブルがない・wait_timeout 秒以内にアドレスが取れないときは
# None を返します
tulip.ethernet()
tulip.ethernet(wait_timeout=20)

# IP アドレスを取得、または接続状態を確認します（Wi-Fi を先に、次に Ethernet を見ます）
ip_address = tulip.ip() # 未接続なら None を返します

# URL の内容をディスクに保存します（wifi が必要）
bytes_read = tulip.url_save("https://url", "filename.ext")

# URL の内容をメモリに取得します（wifi が必要。RAM 使用量に注意）
content = tulip.url_get("https://url")

# PUT の API に URL をアップロードします。file_server.py で使っています
tulip.url_put(url, "filename.ext")

# NTP サーバーから時刻を設定します（wifi が必要）
tulip.set_time() 
```

### SSH

`ssh` は Python で書かれた SSH-2 クライアントです。ネットワーク上の別のマシンに
ログインし、そのシェルを Tulip のテキストコンソールに表示します。

```python
import ssh

# コマンドを 1 つ実行して、その出力を受け取ります
print(ssh.run("192.168.1.10", "me", "uname -a", password="secret"))

# 対話シェル。リモートのシェルが終了すると戻るので、抜けるときは `exit` と入力します
ssh.shell("192.168.1.10", "me", password="secret")

# パスワードの代わりに鍵を使います。パスフレーズなしの OpenSSH RSA 鍵に限ります。
# Tulip 上にコピーしてそのパスを渡してください（`ssh-keygen -p` でパスフレーズを外せます）
ssh.shell("192.168.1.10", "me", key="/user/id_rsa")

# チャネルを自分で操作したい場合の部品
c = ssh.connect("192.168.1.10", "me", key="/user/id_rsa")
c.exec_command("ls /tmp")
while not c.closed: print(c.read())
c.close()
```

暗号方式は 1 通りだけで、交渉の余地はありません。鍵交換 `curve25519-sha256`、
ホスト鍵 `rsa-sha2-256`、暗号 `aes128-ctr`、MAC `hmac-sha2-256` です。標準的な
OpenSSH サーバーはいまも Ed25519 と並べて RSA ホスト鍵を持っているので、これで
接続できます。ただし Ed25519 ホスト鍵**しか**持たないサーバーはここでは検証でき
ないため、無検証で信用するのではなく接続を拒否します（mbedTLS に EdDSA がなく、
このビルドの `hashlib` に SHA-512 もないため、Ed25519 の検証は両方を Python で
書き起こすことになります）。

ホスト鍵は初回接続時に `/user/known_hosts` に記録され、次回以降食い違った場合は
接続せずに `ssh.HostKeyError` を送出します。未知のホストも拒否したい場合は
`accept_new=False` を渡してください。

時間がかかるのは 1 回だけ実行される部分です。ハンドシェイクに約 0.7 秒（X25519 の
スカラー倍 2 回と RSA 署名検証 1 回）、パスワードではなく鍵で認証する場合はさらに
約 1.6 秒かかります。

セッション中はコンソールが本物の端末に切り替わります（後述の `tulip.term_start()`）。
そのため `vi`、`top`、`less`、`tmux` のような全画面プログラムも動きます。xterm の
サブセットで、カーソル位置指定、スクロール領域、行・文字の挿入と削除、代替画面、
自動折り返し、タブストップ、DEC 罫線素片、そしてプログラムが端末に問い合わせたときに
返す応答を実装しています。pty はコンソール自身のサイズで開くので、`stty size` は
画面で見えている通りの値を返します。セッション中にそのサイズが変わった場合はアプリが
ウィンドウ変更を送ります。TFB のフォントを切り替えると桁数が変わり、古い幅のまま折り
返している相手は以降の行のレイアウトをすべて誤るからです。Tab5 では、セッションの
途中で日本語が来てもサイズは動きません。コンソールが切り替わる先はフォント `5`、
つまり 12x16 のコンソールに日本語を足したものであって、別のサイズではありません
（`tulip.tfb_font()` の項を参照）。

解釈できないシーケンスは印字せずに読み捨てます。シェルがプロンプトのたびに送る
ウィンドウタイトルもここに含まれます。書き込みの境界をまたいだシーケンスも継続して
解釈します。ssh はネットワークから届いたぶんをそのまま渡すので、シーケンスは
どこで分断されるか分からないためです。

矢印・Delete・Home・End・Insert・ファンクションキーは端末のシーケンスとして送ります。
形式はプログラムが要求したものに従います。アプリケーションカーソルキーを有効にした
プログラムには `ESC O A` を、シェルには `ESC [ A` を送ります。Page Up と Page Down は
Ctrl-Y と Ctrl-V としてリモートに届きます。このキーボードが以前からそう解釈して
きたためです。

律速は回線ではなく描画です。回線が 77 KB/s なのに対し画面は約 30 KB/s で、全画面の
描き直しに 0.1 秒ほどかかります。大きなファイルを `cat` すると、ネットワークが
出せるはずの速度よりは遅くなります。

Ctrl-C は Python を中断せずリモートのシェルに送られます。セッション中はそれが期待
される動作で、セッションが終わればキーボードは REPL に戻ります。

セッションは画面を借りて返します。コンソールに出ていた内容はセッション開始時に退避され、
終了時に戻ります。そのためアプリを終了してもリモートシェルの表示が REPL 画面に残りません。
セッション中に別アプリへ切り替えたときも 2 つの画面が入れ替わるので、REPL がセッションの
画面を見ることはなく、戻ればセッションの画面もそのまま残っています。

`sftp` は同じ仕組みの接続でファイルを転送します。話す相手はサーバーの SFTP
サブシステムで、`scp` のワイヤプロトコル（OpenSSH 自身が 9.0 以降離れつつあります）
ではありません。OpenSSH サーバーに最初から入っているもの以外、リモート側に必要な
ものはありません。

```python
import sftp

# 片方向ずつ 1 ファイルと、一覧。呼び出しごとに 1 接続です
sftp.get("192.168.1.10", "me", "/etc/hostname", "/user/hostname", password="secret")
sftp.put("192.168.1.10", "me", "/user/song.wav", "music/", key="/user/id_rsa")
print(sftp.listdir("192.168.1.10", "me", "/var/log", key="/user/id_rsa"))

# 複数ファイルを扱うなら接続を開いたまま使います
s = sftp.connect("192.168.1.10", "me", key="/user/id_rsa")
print(s.realpath("."))                    # 相対パスの起点
for name, longname, attrs in s.ls("."):   # longname はサーバー自身の ls -l の行
    print(longname)
s.get("notes.txt")                        # 名前はそのまま、カレントディレクトリへ
s.get("notes.txt", "/user/")              # ディレクトリ指定でも名前はそのまま
s.write_file("hello.txt", "from tulip\n")
print(s.read_file("hello.txt"))
print(s.stat("hello.txt"))                # {'size': 11, 'mode': 33188, ...}
s.mkdir("new"); s.rename("hello.txt", "new/hi.txt")
s.remove("new/hi.txt"); s.rmdir("new")
s.close()
```

`get()` と `put()` は転送したバイト数を返し、`progress(done, total)` コールバックを
受け取ります。16KB ごとに呼ばれ、サーバーがサイズを返さなかった場合 `total` は
`None` です。サーバーが拒否したものは `sftp.SFTPError` になります。これは
`ssh.SSHError` の一種で、サーバー自身のメッセージと、`.code` にステータスコードを
持ちます。`except sftp.SFTPError as e: if e.code == sftp.FX_NO_SUCH_FILE` と書けば、
ファイルが無いのか拒否されたのかを区別できます。

Tab5 の Wi-Fi で実測すると、120KB のファイルがどちら向きでも 1〜2 秒で移ります。
受信は 62 KB/s 前後で安定し、送信は実行ごとに 65〜105 KB/s と振れますが、これは
コードではなく電波の差です。小さいファイルではファイル本体より接続のほうが高くつく
（鍵認証だとハンドシェイクに約 2 秒）ので、1 回で済ませる関数と並んで `connect()`
があります。

以上をアプリにしたものがランチャーの `SSH`（`run('sshterm')` でも起動します）です。
ホスト・ユーザー・パスワードまたは鍵ファイル・ポートの入力フォームを表示し、パスワード
以外を `/user/sshterm.conf` に記憶して、接続するとコンソールをセッションに渡します。
通常の切り替え可能アプリなので、接続中もタスクバーは生きています。別のアプリに切り替えて
戻ってきてもセッションは続いており、タスクバーから終了すれば切断します。行頭で `~.` と
入力しても切断できます（OpenSSH のエスケープと同じです）。

フォームにはキーボードボタンがあります。何もつないでいない Tab5 のためのもので、
オンスクリーンキーボードは最後にタップしたフィールドへ入力します。キーボードは画面の
下半分を占めるため、フィールドや Connect ボタンが隠れないよう、フォームは 2 列に
配置してあります。接続は Connect ボタンのほか、どのフィールドでも Enter で行えます。
オンスクリーンキーボードの改行キーも同じで、送信のためにキーボードをどける必要は
ありません。

Files ボタンを押すと、フォームが転送ページに変わります。リモートのパス、ローカルの
パス、そして Get・Put・List のボタンがあります。List はリモートのディレクトリを右の
枠に表示し、ディレクトリには名前のうしろに `/` を付けるので、これから入力する名前を
見ながら作業できます。転送はフォームのホスト・ユーザー・認証情報で独自の接続を張り
ます。入力したパスワードはアプリが動いているあいだ RAM に保持され（`sshterm.conf`
には書きません）、接続時にフィールドが消えたあとでも転送できます。2 つのパスも
ホストなどと一緒に設定ファイルに記憶されます。このページはフォームの一部なので、
シェルのセッションを始める前か、終えたあとに使う場所です。

## 非同期処理

`asyncio` を同梱しているほか、将来の実行を予約するための、より簡単な `tulip.defer()` コールバックも用意しています。

```python
import asyncio
async def sleep(sec):
    await asnycio.sleep(sec)
    print("done")
asyncio.run(sleep(5))


def hello(t):
    print("hello called with arg %d" % (t))

tulip.defer(hello, 123, 1500) # 1500ms 後に呼ばれます
```


## 音楽 / サウンド

Tulip には AMY シンセサイザーが付属しています。FM、PCM、減算合成、加算合成、部分音合成、フィルタなどをサポートする、非常に多機能な 250 オシレータのシンセです。詳しくは [AMY のドキュメント](https://github.com/shorepine/amy/blob/main/README.md)を参照してください。Tulip 版の AMY はステレオサウンド、コーラス、リバーブを備えています。Juno-6 と DX7 の全パッチに加えて、PCM パッチセットの「小さい」版（29 パッチ）を含みます。Tulip 上で WAVE ファイルをサンプルとして読み込むこともできます。

Tulip は `alles` モジュールを通じて
[Alles](https://github.com/shorepine/alles/blob/main/README.md) のメッシュを Wi-Fi 経由で
制御できます。AMY を動かすリモートスピーカーを何台でも、Tulip 1 台から鳴らせます。
`alles.mesh()` は AMY の出力をメッシュのマルチキャストグループへ差し替えるので、
すでに音を出しているものがそのままメッシュで鳴ります（`amy.send()` を呼ぶスケッチ、
`synth.py`、シーケンサ）。`local=False` を渡すと Tulip 自身のスピーカーは黙り、
純粋なコントローラになります。**忙しい曲では `local=False` を推奨します** — ここで描画すると
メッシュへ送るスケジューラと競合します。Tab5 で `alles_demo` を実測すると、スピーカーだけを
駆動する場合は render load 0.02 でテンポも正確ですが、同じ曲をローカルでも鳴らすと 2 割遅くなり、
声数を絞らないと描画ブロックを超過して半分の速度まで落ちました。

```python
import alles
alles.mesh()                  # ローカルでも鳴らす。メッシュのみなら local=False
alles.map()                   # [(client, ip, clock_ms), ...] 誰がいるか
alles.send(client=1, osc=0, wave=amy.SINE, freq=440, vel=1)   # 1 台だけ
alles.send(osc=0, vel=0)      # client= なし → 全台
alles.local(False)            # ここでの再生を止め、メッシュだけ駆動
alles.sync()                  # {ip: {client, clock_ms, offset_ms, rtt_ms}}
alles.off()                   # 元に戻す
```

2 台用の曲を
[`alles_demo`](https://github.com/MinoruInachi/tulipcc/blob/dev_tab5/tulip/fs/tulip/ex/alles_demo.py)
に用意しています。スピーカーを離して置いて `import alles_demo` すると、旋律が片側の壁から鳴り、
もう片側から返ってきます。各スピーカーはクライアント番号で指定し、全ての音に鳴らす時刻を刻印するので、
2 台は歩調を合わせて鳴ります。

クライアント番号はノード同士が取り決めるラベルなので、**安定した識別子ではありません** —
再起動直後の 2 台は落ち着くまで両方 client 0 を名乗ります。そのため `alles.sync()` は
アドレスをキーにしています。宛先指定にはノード自身のクライアント番号を使います（`alles.map()` が返すもの）。`client=` は
ワイヤ上で `g` として運ばれ、**AMY のパーサはこれを読みません** — 読むのはノード側ファームウェアで、
Alles のファームウェアは読みます。255 を超える `client=` は歴史的にグループ指定で、
`client_id % (client - 255) == 0` のノードが参加しました。`client=` を読まないファームウェア向けに
`to=` もあり、こちらは 1 台ずつユニキャストします（ノードごとに 1 パケット必要になります）。

**ノードは歩調を合わせて鳴ります。**モジュールがそれを引き受けます。全メッセージに「いつ鳴らすべきか」を
示すホスト時刻を `t` として前置し、各ノードはその時刻と自分のクロックの差を保持して、こちらの時刻を
基準にスケジュールします。AMY 本体は絶対時刻フィールドを削除していますが（`parse.c` に
"t no longer used (was time=)" の行が残っています）、Alles 側のファームウェアは `t` を読むので成立します。
鳴らす時刻は `alles.send()` の `at_ms=` で指定でき、省略すれば「できるだけ早く」になります。

ノードに指示したことは、すべてその刻印から `alles.ALLES_LATENCY_MS`（1 秒）後に起こります。これが
ネットワークに許された配送猶予で、数ミリ秒遅れて届いたパケットでも拍の上に乗ります。そして**これが
セットアップに一瞬かかる理由**でもあります。リセットはこの遅延に対してスケジュールされる一方、
パッチの読み込みは到着した瞬間に効くため、リセット直後に楽器を定義すると**リセットが定義の上に
着弾してノードが途中で synth を失います**。先に遅延を待ち切ってください。ずれを自分で確認したい場合は
`alles.sync()` が各ノードのクロック・オフセット・往復時間を返します。

Tulip は、Tulip CC の I2C ポートに接続した CV 出力に AMY の信号をルーティングすることもできます。[Mabee DAC](https://www.makerfabs.com/mabee-dac-gp8413.html) 1〜2 台、あるいは同等の GP8413 構成が必要です。これにより、正確な LFO を CV 経由でモジュラーや古いアナログシンセに送れます。

**Tulip での音楽について、さらに多くの情報は[音楽チュートリアル](music.md)を参照してください。**

### スピーカー音量と、演奏中にリセットがかかるときの対処（Tab5 のみ）

```python
# コーデックの出力ゲイン、0〜100。既定は最大（100）です。
tulip.speaker_volume()      # 現在値を読む
tulip.speaker_volume(60)    # アンプを下げて、設定後の値を返す
```

これは `amy.send(volume=...)` とは別のつまみです。`amy.send(volume=...)` が AMY が
レンダリングする信号そのものをスケールするのに対し、`tulip.speaker_volume()` は
そのあとで ES8388 とクラス D アンプがかけるゲインです。ミックスを変えずに
ボード全体を静かにしたいときはこちらを使ってください。再起動しても保持されず
（コーデックは毎回 100 で立ち上がります）、固定したい場合は `boot.py` に書いてください。

**Tab5 が大きな音を鳴らしている最中にリセットする場合は、コードより先に電源を疑って
ください。** クラッシュのように見えますが違います。シリアルログを確認すると、ボードは
こう出力します。

```
E BOD: Brownout detector was triggered
rst:0x3 (SW_SYS_RESET),boot:0x20c (SPI_FAST_FLASH_BOOT)
```

この行は ESP32-P4 の**ハードウェアのブラウンアウト検出器**が出すもので、3.3 V 電源が
2.6 V を下回ったときにチップをリセットします。ソフトウェアの障害はまったく違う見た目に
なります（`Guru Meditation`、あるいはレジスタダンプ付きの
`abort() was called at PC ...`）。

電源を引き下げているのはスピーカー・アンプが引く電流なので、効く変数は**音量**であって
パッチではありません。Tab5 での実測（2026-10-07、dpwe ピアノ `patch=256` を 4 声、
3 本指で鍵盤を走らせる負荷、1 ケース 2 分）では、AMY 既定の `volume=1.0` で 5 回中
5 回ブラウンアウトし、0.5 / 0.25 / 0.05 ではいずれも完走しました。ピアノが特別なわけ
ではなく、Juno (`patch=0`) の 8 声は既定では完走しますが `volume=3.0` まで上げれば
同じく落ちます。ピアノが真っ先に出るのは単に同梱パッチの中で最も密（1 声あたり 25
オシレータ、Juno は 6、DX7 は 8）かつ大きく、4 声・`volume=0.5` でもすでにフルスケールの
89% に達するためです。既定の 1.0 ではその倍の信号になり長時間クリップし続け、クリップ
した波形はピーク値から想像するよりはるかに大きな電力を出します。

実際に問題になるかどうかを決めるのは電源です。

- **USB-C をハブ経由で PC に繋いだ構成が失敗するケースです。** PC のポートは
  500〜900 mA で、バスパワー・ハブならそれを各ポートで分け合います。
- **バッテリーを装着していても、USB が繋がっている間は助けになりません。** ボードは
  VBUS から給電され、バッテリーは**充電される側**に回るので、負荷の段差をバッテリーが
  吸収せず、さらに充電電流がポートの取り分を食います。実機で確認済みです。ハブ経由では
  毎回リセットした同じ演奏が、バッテリー駆動では問題なく鳴りました。
- **バッテリー駆動のみ、AC アダプタ直結、セルフパワー・ハブのいずれでも解消します。**

弱い電源のまま使わざるを得ない場合は、2 つある音量のどちらかを下げてください。
どちらでも効きますが、直すものが違います。

- `tulip.speaker_volume(50)` だけでリセットは止まります。既定ゲインで 5 回中 5 回
  ブラウンアウトした同じ演奏が、50 では**クリップしたまま**（`peak` 32767、
  `clipped_samples` 31678）2 分間完走しました。電源を引き下げているのがデジタル側では
  なく**アンプの引く電流**であることの、最も明確な証拠です。
- `amy.send(volume=0.5)` はクリップ自体も止まるので、音もきれいにしたいならこちらです。
  `tulip.audio_diag()[7]`（`clipped_samples`）を見て 0 のままであることを確認してください。

### synth

確保できるシンセサイザーを管理する AMY のラッパーを提供しています。これらはボイススティールや、下層のシンセパッチ用のオシレータ確保を面倒見てくれます。ほとんどの用途ではこちらの利用をおすすめします。より直接的な制御が必要なら AMY を使えます。

`synth.PatchSynth` を使うと、内蔵パッチをベースにしたシンセサイザーを作れます。0〜127 は Juno-6 のパッチ、128〜255 は DX-7 のパッチ、256 はピアノです。自分でパッチを作ることもできます。

```python
syn = synth.PatchSynth(num_voices=2, patch=143) # 2 音ポリフォニー、パッチ 143 は DX7 BASS 2
```

Juno-6 のベースと DX7 のパッドのように、マルチティンバーで鳴らしたい場合は次のようにします。

```python
synth1 = synth.PatchSynth(num_voices=1, patch=0)  # Juno
synth2 = synth.PatchSynth(num_voices=1, patch=128)  # DX7
synth1.note_on(50, 1)
synth2.note_on(50, 0.5)
synth1.note_off(50)
```

`OscSynth` は、管理されたシンセとして AMY オシレータのパラメータを直接制御できます。

```python
syn = synth.OscSynth(wave=amy.PCM, preset=10) # PCM 波形タイプ、preset=10（808 のカウベル）
```

`OscSynth` と `amy.load_sample` を使えば、Tulip のストレージ上の WAV ファイルからサンプルを読み込めます。

```python
amy.load_sample('sample.wav', preset=50)
s = synth.OscSynth(wave=amy.PCM, preset=50)
s.note_on(60, 1.0)
```

シンセのリソースを解放するには `syn.release()` を使います。

好みの構成にシンセを設定できたら、その状態を保存して次回起動時に復元できます。`tulip.save_synth_state()` は、すべての AMY シンセの現在の構成を読み取り、それを復元するコマンドを `boot.py`（または指定したファイル）の末尾に追記します。再度保存すると、以前保存した状態は置き換えられます。

```python
tulip.save_synth_state()  # 現在のシンセ状態を boot.py に追加します
tulip.save_synth_state('my_setup.py')  # 後で execfile() するために別ファイルに保存することもできます
```


### AMY の低レベル制御

`amy.py` を使えば AMY シンセサイザーを直接制御できます。

```python

amy.send(volume=4) # 音量を変更
amy.send(reset=amy.RESET_ALL_NOTES) # 鳴っている音をすべて停止
amy.reset() # 音を止め、さらにシンセを全消去します -- 下の注意を参照
amy.send(synth=1, patch=129, num_voices=1) # シンセ 1 に DX7 のパッチを設定
amy.send(synth=1, note=45, vel=1) # 音を鳴らします
amy.send(synth=1, pan=0) # 左チャンネルに設定
amy.send(synth=1, pan=1) # 右チャンネルに設定
```

**`amy.reset()` と `amy.examples` のデモはシンセを全消去します。** `amy.reset()` は AMY の
`instruments_reset()` を実行し、`midi.py` が構成したシンセをすべて破棄します。
`amy.examples.example_*` のデモも冒頭で `amy.send(reset=amy.RESET_ALL_OSCS)` を撃つので同じです。
AMY にはこれを Python へ伝える手段がなく、シンセ番号を保持している Python オブジェクトは、
指し示す先が消えた後も完全に正常に見えます。そこへ送られた音は**エラーも警告もなく**捨てられます。

`midi.config` が持っているものは自力で復帰します。`amy.instrument_generation` がこの種のリセットを
数えており、`synth.PatchSynth` はその値が動いたことに気づくと次の音を鳴らす時にシンセを作り直します。
戻るのはシンセの**構成**（パッチ、ポリフォニー、フラグ）なので、その後 `update_oscs()` で加えた変更は
再送されません。`synth=` の番号を自分で指定して鳴らしているシンセは追跡対象外で消えたままなので、
設定を送り直すか、次から始め直してください:

```python
midi.add_default_synths() # チャンネル 1 に Juno、10 にドラム、0 にブリープ
```

何も消さずに音だけ止めたい場合は、`amy.reset()` ではなく
`amy.send(reset=amy.RESET_ALL_NOTES)` を使ってください。

自分の WAVE ファイルを楽器のように鳴らせるサンプルとして読み込むには、`amy.load_sample` を使います。

```python
# 容量と RAM を節約するため、WAVE ファイルは 11025 か 22050Hz にダウンサンプルしておくとよいでしょう。SR は自動検出します。
amy.load_sample("flutea4.wav", preset=50) # ステレオの場合はモノラルに変換されます。preset 番号は任意です

# 任意で、ループの開始点と終了点（サンプル単位）、およびサンプルの基準 MIDI ノートを指定できます。
# WAVE ファイルのメタデータに含まれていれば自動検出します（多くのサンプルパックに含まれています）。
amy.load_sample("flutea4.wav", midinote=81, loopstart=1020, loopend=1500, preset=50)

# このプリセット番号は AMY の PCM サンプルプレーヤーで使えるようになります。
amy.send(osc=20, wave=amy.PCM, preset=50, vel=1, note=50)

# 確保済みのプリセットを解放できます:
amy.unload_sample(50) # RAM とプリセットスロットを解放します
amy.reset() # 確保済みの PCM プリセットをすべて解放します
```

Tulip Desktop や Web、あるいは AMYboard / AMYchip を I2C でハードウェア Tulip に接続している場合は、オーディオ入力も使えます。これはできたばかりの機能で、よい API を検討中です。今のところ、任意のオシレータにオーディオ入力の L または R チャンネルを流し込めます。

```python
amy.send(osc=0, wave=amy.AUDIO_IN0, vel=1)
amy.echo(1, 250, 500, 0.8) # オーディオ入力にエコーをかけます
```


Tulip CC で CV 経由で信号を送るには（ハードウェアのみ）:

```python
amy.send(osc=100, wave=amy.SAW_DOWN, freq=2.5, vel=1)
tulip.amy_set_external_channel(100, 1) # osc, channel
# external_channel = 0 - CV 出力なし。音声にルーティングされます（デフォルト）
# external_channel = 1 - 1 台目の GP8413 / dac の 1 チャンネル目
# external_channel = 2 - 1 台目の GP8413 の 2 チャンネル目
# external_channel = 3 - 2 台目の GP8413 の 1 チャンネル目
# external_channel = 4 - 2 台目の GP8413 の 2 チャンネル目

# あるいは mabeedac ライブラリで CV 信号を直接送ることもできます:
import mabeedac
mabeedac.send(volts, channel=0)
```

Tulip には独自の [`music.py`](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/music.py) も同梱されており、コードから和音、進行、スケールを作れます。

```python
import music
chord = music.Chord("F:min7")
for i,note in enumerate(chord.midinotes()):
    amy.send(wave=amy.SINE,osc=i*9,note=note,vel=0.25)
```

## 音楽シーケンサ

Tulip は常に AMY のライブシーケンサを走らせており、複数の音楽プログラムが共通のクロックを共有しながら動けます。`seq = sequence.AMYSequence(length, divider)` としてから `seq.add(offset, function, args)` で AMY のシーケンスを制御できます。

AMY のシーケンスは `length` と `divider` で定義されます。`divider` は音符の長さの分母として設定します。このシーケンスをイベントのパターンにしたい場合は `length` で指定します。これはループ内でそのイベントがいくつ起きるかを表します。16 ステップで 8 分音符のドラムマシンなら、`length` が 16、`divider` が 8 です。4 分音符 8 個分のパターンなら、`length` が 8、`divider` が 4 です。

繰り返しのイベントは欲しいがパターンは不要という場合は、`length` を 1 にできます。シーケンスは指定した `divider` の音符長で単に繰り返されます。たとえば 32 分音符ごとに何かを起こしたいなら、`length` を 1、`divider` を 32 にします。

`length` を 0 にすることもでき、その場合はティックを絶対時刻で指定できます。MIDI イベントレコーダーのように、繰り返さないシーケンスに便利です。`divider` を好きな音符長にし、`length` を 0 にするだけです: `AMYSequence(0,8)`。あとは開始位置からの絶対的な音符長でイベントを追加できます。

`divider` は 1 から 192 まで設定でき、`length` は任意の数にできます。異なる divider と length を持つ複数のシーケンスを同時に走らせられます。

**AMY のシーケンサでシーケンスできるのは AMY の音楽イベント（MIDI、ノートオン、`synth`、`amy.send`、パラメータ変更）だけです。**

音楽シーケンサを使うには `seq = sequencer.AMYSequence(length, divider)` とします。その後 `seq.add(position, function, [args])` で新しいイベントを追加します。`position` はパターン内の位置（`length` が 0 なら任意の未来の位置）で、そこに `function` をスケジュールします。ドラムマシンの例では 8 分音符 16 個のパターンを組んでいるので、インデックス 0 が最初の打点、15 が最後です。最後に、その関数に渡したい引数を指定します。`synth.note_on` は 2 つ取ります（ノート番号とベロシティ）。`pan=0.1` のような他のパラメータをキーワード引数として渡すこともできます。`seq.add()` は追加されたイベントを返します。このイベントを保持しておけば、後で個々のイベントを更新・削除できます。`e = seq.add(0, func)` としておけば、`e.update(0, new_func)` で新しい関数に更新したり、`e.remove()` で削除したりできます。

### Python のシーケンサ

**任意の Python 関数を音楽シーケンサに合わせてスケジュールする**には（たとえばドラムパターンの再生に合わせて LED アニメーションを表示するよう画面を更新したい場合など）、`sequence.TulipSequence(divider)` を使えます。Tulip 全体で `TulipSequence` は最大 8 個までなので、アプリは 1 つだけ使うようにしてください。任意の Python をシーケンスしたいなら、望みの divider で `sequence_callback` を 1 つ設定します。クロックは `TulipSequence` と `AMYSequence` で共有されます。たとえばドラムマシンが `AMYSequence(16, 8)` なら、描画更新のコードには `TulipSequence(8)` を使います。8 分音符ごとに、ドラムパターンと同期して呼ばれます。

実際の使い方は [`drums`](https://github.com/shorepine/tulipcc/blob/main/tulip/shared/py/drums.py) アプリを参照してください。

Tulip のシーケンサを使うには `seq = sequence.TulipSequence(divider, func)` とします。`func` は AMY のシーケンサと同期して `divider` ごとに呼ばれます。`seq.clear()` で停止できます。

### シーケンサの例

両方のシーケンサを使う例を示します。

```python
import sequencer
syn = synth.PatchSynth(num_voices=1, patch=0) # 制御するシンセサイザーを作ります

arp_notes = [48,50,52,49,56,58,60,57]

def print_every_other_note(x):
    print("hit! %d" %(x))

music_seq= sequencer.AMYSequence(16, 8) # 8 分音符を 16 個

# 8 分音符ごとに現在のティックを表示します
print_seq= sequencer.TulipSequence(8, print_every_other_note) # 8 分音符ごと
for i in range(16):
    # インデックス i に、シンセのノートオンをパラメータ (arp_notes[i%8], 1) でスケジュールします
    music_seq.add(i, syn.note_on, [arp_notes[i%8], 1])


def stop():
    music_seq.clear() # このシーケンスからスケジュール済みのノートをすべて削除
    print_seq.clear() # このシーケンスからスケジュール済みのイベントをすべて削除
    syn.release() # シンセを停止
```

システム全体の BPM（1 分あたりの拍数、つまり 4 分音符数）は、AMY の `sequencer.tempo(120)` で設定・取得できます。

**Tulip での音楽について、さらに多くの情報は[音楽チュートリアル](music.md)を参照してください。**

## MIDI

[AMY](https://github.com/shorepine/amy) を通じて、Tulip は外部の音楽機材と接続するための MIDI 入出力をサポートしています。入ってくる MIDI メッセージに即座に反応する Python のコールバックを設定できます。MIDI 出力へメッセージを送ることもできます。

MIDI はシリアル（Tulip CC の 3.5mm コネクタ）でも、`USB-KB` コネクタを使った USB でも利用できます。なお、この USB は**ホスト**用コネクタです。USB MIDI キーボードや USB MIDI インターフェースを Tulip に接続できますが、Tulip を「USB MIDI ガジェット」としてコンピュータに直接つなぐことはできません。Tulip でコンピュータを制御したい場合は、コンピュータ側の MIDI インターフェースに Tulip の MIDI 出力を配線してください。

USB MIDI アダプタを接続している場合、Tulip からの MIDI 出力は USB と TRS の両方のコネクタに出ます。MIDI 入力は TRS と USB のどちらからでも入ってきます。

デフォルトでは、Tulip は AMY のライブ MIDI シンセサイザーモードで起動します。ノートオン、ノートオフ、プログラムチェンジ、ピッチベンドの各メッセージはポリフォニーとボイススティール付きで自動的に処理され、ユーザーが何もしなくても Tulip が音を鳴らします。

デフォルトでは、チャンネル 1 の MIDI ノートは Juno-6 のパッチ 0 に対応し、チャンネル 10 の MIDI ノートは（ドラムマシンのように）PCM サンプルを鳴らします。

どのボイスに送るかは `midi.config.add_synth(channel=channel, synth=synth)` で調整できます。たとえばチャンネル 2 で DX7 のパッチ 129 を鳴らすには、`midi.config.add_synth(channel=2, synth=synth.PatchSynth(patch=129, num_voices=1))` とします。`channel=2` は MIDI チャンネル（1〜16 のインデックスを使います）、`patch=129` は AMY のパッチ番号、`num_voices=1` はそのチャンネルとパッチでサポートしたいボイス数（ポリフォニー）です。

（目安として、Tulip CC は Juno-6 なら合計 6 ボイス程度、DX7 なら 8〜10 ボイス、PCM なら合計 20〜30 ボイス、より単純なオシレータのパッチならさらに多くを同時に扱えます。）

これらのマッピングは起動時にデフォルトへ戻ります。保存したい場合は `add_synth` のコマンドを boot.py に入れてください。

自分のプログラムで独自の MIDI コールバックを設定できます。`midi.add_callback(function)` を呼ぶと、（2 バイトまたは 3 バイトの）MIDI メッセージのリストを引数として `function` が呼ばれます。これらのコールバックは、デフォルトの MIDI コールバック（MIDI 入力でシンセの音を鳴らすもの）と並行して呼ばれます。

Tulip Desktop では、MIDI は macOS 11.0（Big Sur、2020 年リリース）以降で「IAC」MIDI バスを使って動作します（Linux と Windows ではまだまったく動きません）。これにより、同じコンピュータ上で動く任意のプログラムと Tulip の間で MIDI を送受信できます。MIDI プログラムのポート一覧に「IAC」が見当たらない場合は、Audio MIDI 設定を開き、MIDI スタジオを表示し、「IAC ドライバ」アイコンをダブルクリックして「装置はオンライン」になっているか確認してください。

macOS 版 Tulip Desktop の SYSEX 処理は、macOS 14.0（Sonoma、2023 年リリース）以降でのみ動作します。

Tulip Web では、MIDI（SYSEX を含む）は多くのブラウザで「そのまま動き」ますが、Safari では動きません。

`tulip.midi_local()` を使えば、MIDI メッセージを「ローカルに」、たとえばハードウェアの MIDI 入力を待っている実行中の Tulip プログラムに送ることもできます。

```python
def callback(m):
    if(m[0]==144):
        print("Note on, note # %d velocity # %d" % (m[1], m[2]))

midi.add_callback(callback)
midi.remove_callback(callback) # コールバックを解除します

def callback(message):
    print(message[0]) # MIDI 入力メッセージの先頭バイト

tulip.midi_out((144,60,127)) # ノートオンメッセージを送ります
# tulip.midi_out(bytes) # bytes でもリストでも送れます

tulip.midi_local((144, 60, 127)) # ローカルバスにノートオンを送ります
```

### MIDI リアルタイムクロック同期（`F8`/`FA`/`FC`）

MIDI のリアルタイム同期は**デフォルトでオフ**です。Tulip のシーケンサは独自のテンポを保ち、リアルタイムメッセージも送りません。

これは `tulip.external_midi_sync(x)` で制御します。

```python
tulip.external_midi_sync(False)     # デフォルト: 内部クロック。リアルタイムメッセージを無視し、送信もしません
tulip.external_midi_sync(True)      # 外部の MIDI リアルタイム同期に追従（Tulip がクロックスレーブ）
tulip.external_midi_sync(send=True) # MIDI リアルタイム同期を送信（Tulip がクロックマスター）
```

追従する場合（`True`、モード `1`）:
- MIDI `F8`（タイミングクロック）がシーケンサの外部テンポ同期を駆動します。
- MIDI `FA`（スタート）がシーケンサを開始します。
- MIDI `FC`（ストップ）がシーケンサを停止します。

送信する場合（`send=True`、モード `2`）:
- Tulip は自身の `tulip.seq_bpm()` のテンポから導いた 24 PPQ で `F8`（タイミングクロック）を、設定された MIDI インターフェースへ送出します。シーケンサのトランスポートが停止していてもクロックは流れ続けるので、下流の機材はテンポにロックされたままになります。
- `FA`（スタート）／`FC`（ストップ）は、シーケンサのトランスポートが開始・停止したとき（`sequencer.start()` / `sequencer.stop()` など）に送られます。

### MIDI SYSEX

Tulip は MIDI の sysex メッセージを特別に扱います。Tulip のメモリ制約のため、`tulip.midi_in()` は SYSEX メッセージを返しません。ただし AMY-over-SYSEX のために SYSEX メッセージは常に解析しており、これにより AMY のワイヤメッセージを MIDI 経由で送れます。

Tulip で MIDI の sysex メッセージを受け取って解析したい場合は、`midi.sysex_callback` を次のように設定します。

```python
def scb(message):
    print("Received sysex message of %d bytes" % (len(message)))

midi.sysex_callback = scb
```

こうすると、MIDI SYSEX メッセージが届くたびに `message` を引数としてこの関数が呼ばれます。SYSEX メッセージは一度に 16KB までに制限しています。

`sysex_callback` を設定していない場合、AMY-over-SYSEX 以外の SYSEX メッセージは解析されません。`midi_in` 関数が SYSEX メッセージを受け取ることはありません。

SYSEX メッセージを送るには、通常どおり `midi_out` を使うだけです: `tulip.midi_out([0xf0, 0x01, 0x02, 0x03, 0xf7])`。

**Tulip での音楽について、さらに多くの情報は[音楽チュートリアル](music.md)を参照してください。**

### AMY-over-MIDI SYSEX

Tulip では AMY のメッセージを MIDI 経由で送れます。これにより、MIDI 接続（USB でも UART でも）で別の AMY デバイスを制御できます。`midi.sysex_amy` を使えば、任意の AMY メッセージを MIDI SYSEX 経由に簡単にルーティングできます。

```python
amy.override_send = midi.sysex_amy
amy.reset()
amy.send(osc=0, vel=1, freq=440) # このメッセージが SYSEX 経由で送られます
```

接続されている AMY デバイス（AMYboard、Tulip、コンピュータ上の Python）はこのメッセージに反応します。




### Bluetooth MIDI（Tab5）

Tab5 では MIDI を Bluetooth LE 経由で送受信できます。ESP32-P4 自体は無線を
持っていません。BLE のコントローラはボード上の ESP32-C6 側にあり、Wi-Fi が
すでに使っている ESP-HOSTED のリンクに HCI を多重化して P4 に届きます。
ホストスタック（NimBLE）は P4 側で動きます。土台は素の MicroPython の
`bluetooth` モジュールで、それを frozen モジュールの `blemidi` が包んでいます。
方式は BLE MIDI（MMA/Bluetooth SIG の "MIDI over BLE" プロファイル。macOS、
iOS、市販のワイヤレス MIDI キーボードが話すもの）です。C6 は BLE 専用なので、
クラシック Bluetooth の経路はありません。

どちらの役割でも動きます。

```python
import blemidi

# Tulip を楽器側にする: Mac、iPad、iPhone から "Tulip Tab5" に接続して演奏する。
# アドバタイズは継続し、相手が切断したあとも再開します。
blemidi.peripheral()

# Tulip をホスト側にする: BLE MIDI キーボード（CME WIDI、KORG microKEY Air、
# Yamaha MD-BT01 など）を探して接続する。見つかれば名前、なければ None。
blemidi.keyboard()

blemidi.send((0x90, 60, 100))  # MIDI 出力。リンクの相手に送ります
blemidi.status()               # アドバタイズ状況、接続数、パケット数
blemidi.stop()                 # リンクを切り、アドバタイズを止めます
```

受信したメッセージは `tulip.midi_local()` に渡されます。これは AMY 自身の MIDI
入力経路なので、Bluetooth のキーボードは USB のものとまったく同じように振る舞い
ます。設定なしで音が鳴り、`midi.config` のチャンネル割り当ても効き、
`midi.add_callback()` で登録したコールバックにもすべてのメッセージが届きます。
BLE-MIDI のタイムスタンプバイトの除去、ランニングステータス、複数パケットに
分割された sysex の扱いは `blemidi` が行います。

`blemidi.send()` は `tulip.midi_out()` と同じものを受け付けます。リスト、タプル、
`bytes` のどれでもよく、1 つに複数のメッセージや sysex を入れて構いません。
メッセージごとに BLE-MIDI のタイムスタンプを付け、1 パケットに収まらない分は
分割して送るので、`blemidi.send([0xC0, 5, 0x90, 60, 100])` は USB と同じく
プログラムチェンジとノートになります。`run('ble_midi_out')` で、`run('midi_out')`
と同じ一巡りを Bluetooth で試せます。

知っておく価値のある点が 2 つあります。

- リンクが切れたとき、`blemidi` は全 16 チャンネルにオールノートオフを送ります。
  BLE MIDI の書き込みは応答を期待しない方式なので、ノートオフを書いた直後に切断
  した相手ではその書き込みが失われます。これをしないとノートが鳴り続けます。
- BLE スタックは 1 回の起動につき 1 度だけ立ち上がります。`blemidi.stop()` は
  リンクとアドバタイズを止めますがスタックは動かしたままです。2 度目の起動は
  Bluetooth のホストタスクをデッドロックさせるため、再起動は行いません。

`blemidi` は Tab5 専用です。他の Tulip には Bluetooth の無線がないため、
`import blemidi` は失敗します。

## グラフィックスシステム

Tulip の GPU は 3 つのサブシステムで構成されており、描画順は次のとおりです。
 * ビットマップグラフィックス面（BG）。画面より一回り大きく（Tulip CC では 1024+128 x 600+100、Tab5 では 1280+160 x 720+120）、x および y のスクロール速度レジスタを持ちます。図形プリミティブや UI 要素の描画は BG に対して行われます。
 * テキストフレームバッファ（TFB）。BG の上に 8x12 の固定幅テキストを 256 色で描画します。
 * TFB（さらにその下の BG）の上にあるスプライトレイヤ。スプライトレイヤは高速で、画面のクリアが不要で、スキャンラインごとに描画され、ビットマップのカラースプライトを描けます。

Tulip の GPU は、解像度とディスプレイクロックに応じた固定 FPS で動きます。ディスプレイクロックは変更できますが、1 ラインあたりのスプライトやテキストタイルの余裕は減ります。Tulip CC のデフォルトは 28MHz で、34FPS です。これはエディタや REPL といったテキスト用途において、速度と安定性のバランスが取れた値です。

ゲームやアニメーション用に、フレーム完了割り込みの Python コールバックを設定できます。


```python
# 直近 100 フレームで計算した現在の GPU 使用率を、最大に対する割合で返します
usage = tulip.gpu()

# ディスプレイクロックに基づく現在の FPS を返します
fps = tulip.fps() 

# 3 つの GPU サブシステムをすべて初期状態に戻し、BG とスプライト RAM をクリアし、TFB もクリアします。
tulip.gpu_reset()

# ディスプレイクロックを MHz 単位で取得・設定します。現在のデフォルトは 18 です。
# クロックが高いほどアニメーションは滑らかになりますが、CPU が描画準備に使える時間は減ります
clock = tulip.display_clock() 
tulip.display_clock(mhz)

# 画面の幅と高さを取得する便利関数です。
# これは tulip.timing() が返す最初の 2 値そのものです
(WIDTH, HEIGHT) = tulip.screen_size()

# ディスプレイクロックが変な状態になったら、次のようにして再起動できます
tulip.display_restart() # gpu_reset() のようにデータをクリアすることはありません

# 手動でディスプレイを停止・開始することもできます。CPU に加えて GPU のリソースも必要な
# 重い処理をしたい場合や、ディスクアクセスを速くしたい場合に便利です
tulip.display_stop() # Tulip 自体は動き続けます
tulip.display_start()

# 毎フレーム実行するフレームコールバックの Python 関数を設定します
# ゲームをより簡単に作る方法としては UIScreen の game モードを参照してください
game_data = {"frame_count": 0, "score": 0}
def game_loop(data):
    update_inputs(data)
    check_collisions(data)
    do_animation(data)
    update_score(data) # など
    data["frame_count"] += 1

tulip.frame_callback(game_loop, game_data) # 毎フレームのコールバック呼び出しを開始します
tulip.frame_callback() # コールバックを無効化します

# 画面の明るさを 1-9 で設定します（9 が最大）。デフォルトは 5 です。
tulip.brightness(5)

# 次の GPU エポック（100 フレーム）時点の GPU 使用状況（FPS、GPU に費やした時間）を stderr に表示します
tulip.gpu_log()
```

## グラフィックスの背景面

背景面（BG）は、画面に対して幅の 1/8、高さの 1/6 の余白（最低でも 128 x 100）を加えたサイズです。Tulip CC では、可視部分 1024x600 に対して 1024 + 128 x 600 + 100 になります。Tab5 では可視部分 1280x720 に対して 1280 + 160 x 720 + 120 です。（可視部分は `tulip.timing()` で変更できます。）この余白は、ダブルバッファリング、ハードウェアスクロール、後で blit するためにビットマップデータを「画面外」に置いておく用途（固定のビットマップ RAM として扱えます）に使えます。BG が最初に描画され、その上に TFB とスプライトレイヤが描かれます。

水平スクロールが届くのはこの余白までです。余白幅を超える `x_offset` を指定すると、あるラインの読み出しが面内の行末を越えて次の行に入り込み、絵が 1 行ぶんずれて見えます。背景を継ぎ目なくループさせるには、いちばん左の余白幅ぶんの列を面のいちばん右にコピーしておき、オフセットが余白幅に達したら 0 にリセットします。垂直スクロールにはこの制限はありません。`y_offset` は行全体を選ぶので、面の高さ全体できれいに折り返します。

UI の操作（LVGL や `tulip.UI` 配下のもの）も BG に描画します。BG の描画操作と LVGL を併用する場合は、互いに上書きし合う可能性があるので注意してください。

Tulip は 256 色の RGB332 を使います。パレットは次のとおりです。

![tulip_pal](https://github.com/shorepine/tulipcc/blob/main/docs/pics/rgb332.png?raw=true)

**Tab5 では BG プレーンが RGB565（65,536 色）です。** 以下の API はいずれも従来どおり 0-255 のパレット番号を受け付け、パレット番号は他のボードと同じ色に描かれるので、パレット向けに書いたプログラムはそのまま動きます。加えて、色を取る引数（以下の `pal_idx` と、`tfb_str` の `fg` / `bg`）には 0-255 の `(r, g, b)` タプルも渡せ、その色を直接指定できます。0-255 の範囲外の整数はエラーになります。`bg_png` は PNG の色をそのまま保つので、事前に 255 色へ減色する必要はありません。`bg_pixel(x, y)` は従来どおり最も近いパレット番号を返し、`bg_pixel_rgb(x, y)` はピクセルをそのまま読み出します。`bg_bitmap` と `sprite_bitmap` の生バイト列は 1 ピクセル 1 バイトではなく 2 バイト（RGB565 リトルエンディアン）になり、`screenshot()` は RGB の PNG を書き出します。透明色はこれまでどおりパレット番号 `0x55` です。

```python
# Tab5 のみ: パレットと並行して使えるフルカラー指定
tulip.bg_rect(10, 10, 100, 100, (255, 128, 0), 1)
tulip.bg_pixel(x, y, (30, 144, 255))
(r, g, b) = tulip.bg_pixel_rgb(x, y)
tulip.tfb_str(0, 0, "hello", 0, (255, 255, 0), (0, 0, 80))
```


```python
# BG のピクセルを設定・取得します
pal_idx = tulip.bg_pixel(x,y)
tulip.bg_pixel(x,y,pal_idx)  # 8 ビット RGB332 モードでは pal_idx は 0-255 です

# パックされたパレット色と r,g,b を相互変換します
pal_idx = tulip.color(r,g,b)
(r,g,b) = tulip.rgb(pal_idx)

# PNG ファイルの内容を背景に設定します。
# RAM とディスク容量を節約するため、Tulip に移す前に PNG を 255 色に変換することをおすすめします
# Imagemagick なら: convert input.png -colors 255 output.png
# ディザリングありなら: convert input.png -dither FloydSteinberg -colors 255 output.png
png_file_contents = open("file.png", "rb").read()
tulip.bg_png(png_file_contents, x, y)
# PNG のファイル名を直接渡すこともできます
tulip.bg_png(png_filename, x, y)

# x,y から width,height 分のビットマップ領域を x1,y1 にコピーします
tulip.bg_blit(x,y,w,h,x1, y1)

# blit に追加のパラメータを渡すと、アルファ色（0x55）をコピーしません。BG 画像の合成に便利です
tulip.bg_blit(x,y,w,h,x1, y1, 1)

# BG の矩形をビットマップデータ（RGB332 の pal_idx）で設定・取得します
tulip.bg_bitmap(x, y, w, h, bitmap) 
bitmap = tulip.bg_bitmap(x, y, w, h)

# BG を指定色、またはデフォルトでクリアします
tulip.bg_clear(pal_idx)
tulip.bg_clear() # デフォルトを使用

# 描画プリミティブ。いずれも BG に書き込みます。
# スプライトに使いたい場合は、画面外に描いてから bg_bitmap で取り出せます。
# 図形を塗りつぶしたい場合は filled に 1 を、そうでなければ 0 を指定するか省略します
tulip.bg_line(x0,y0, x1,y1, pal_idx, [width])
tulip.bg_bezier(x0,y0, x1,y1, x2,y2, pal_idx)
tulip.bg_circle(x,y,r, pal_idx, filled) # x と y は中心
tulip.bg_roundrect(x,y, w,h, r, pal_idx, filled)
tulip.bg_rect(x,y, w,h, pal_idx, filled)
tulip.bg_triangle(x0,y0, x1,y1, x2,y2, pal_idx, filled)
tulip.bg_fill(x,y,pal_idx) # x,y から塗りつぶし（フラッドフィル）
tulip.bg_str(string, x, y, pal_idx, font) # 文字と同様ですが文字列を描きます。x と y は左下。font は 0-18 の番号
tulip.bg_str(string, x, y, pal_idx, font, w, h) # w,h の中でテキストを中央揃えにします

"""
  BG のスクロールレジスタを設定します。
  line は可視ライン番号（0-599）。
  x_offset はそのラインの x 方向オフセットのピクセル数（デフォルトは 0）
  y_offset はそのラインの y 方向オフセットのピクセル数（デフォルトはライン番号）
  x_speed は 1 フレームあたり x_offset に加算するピクセル数（デフォルトは 0）
  y_speed は 1 フレームあたり y_offset に加算するピクセル数（デフォルトは 0）

  たとえば BG を 1 フレームあたり 2 ピクセル上にスクロールするには
  for i in range(600):
    tulip.bg_scroll(i, 0, i, 0, -2) 

"""
tulip.bg_scroll(line, x_offset, y_offset, x_speed, y_speed)
tulip.bg_scroll() # デフォルトに戻します

# 個別のレジスタを変更します
tulip.bg_scroll_x_speed(line, x_speed)
tulip.bg_scroll_y_speed(line, y_speed)
tulip.bg_scroll_x_offset(line, x_offset)
tulip.bg_scroll_y_offset(line, y_offset)

# スクロールレジスタを使って、表示中の BG をその右隣のものと「入れ替え」ます
# 1 回目の swap で 1024,0 が BG の左上ピクセルになり、2 回目の swap で 0,0 に戻ります
tulip.bg_swap()
```

### フォント

Tulip には 3 種類のフォントが内蔵されています。

 - TFB フォント: TFB 用の固定サイズフォントを 6 つ同梱しています（後述）。`tulip.tfb_font()` で実行時に切り替えられます。
 - LVGL フォント: [LVGL には `lv.font_montserrat_12` などのフォントが付属しています](https://docs.lvgl.io/master/details/main-modules/font.html)。これらはグリフが多く、一部の Unicode 文字を扱え、（Tulip のランチャーで表示しているような）シンボルも含みます。
 - Tulip フォント: `bg_str` などで使うフォントを 20 種類同梱しています。`lv.tulip_font_13` のように参照すれば LVGL のウィジェットでも使えます。

フォント 19 が日本語フォントで、Tulip のフォントの中で唯一 ASCII 以外を持ちます。日本の
東雲（Shinonome）フォントを源流に持つパブリックドメインのビットマップフォント
efont Biwidth 16 で、8x16 の半角欧文と 16x16 の全角日本語が同一デザインとして
1 つのフォントに入っています。そのため和欧混在の行でも、ボックス・ベースライン・
線の太さが揃い、別々のフォントを継ぎ足したような不揃いになりません。ASCII、
ひらがな、カタカナ、そして漢字 3449 字（常用漢字と人名用漢字に少し足したもの。
JIS X 0208 の全体ではありません）を収録しています。フォントに無い文字は 〓 で
描かれます（組めなかった文字を示す日本語の慣習）ので、桁がずれません。
搭載はボードごとのコンパイル時の選択で、Tab5・Tulip Desktop・Tulip Web には
入っていますが ESP32-S3 のボードには入っておらず、そこでは `tulip.tfb_font(3)`
はエラーになります。

![IMG_3339](https://user-images.githubusercontent.com/76612/229381546-46ec4c50-4c4a-4f3a-9aec-c77d439081b2.jpeg)


## テキストフレームバッファ（TFB）

TFB は 6 つの内蔵固定幅フォントに対応しており、`tulip.tfb_font(x)` で実行時に切り替えられます。

 - `0`: デフォルトの 8x12 フォント
 - `1`: 小さい 6x8 フォント
 - `2`: 大きい 12x16 フォント
 - `3`: 日本語 16 ドット — 半角セルは 8x16、全角文字はその 2 セル分
 - `4`: 同じフォントをピクセル 2 倍化したもの — 半角セル 16x32、全角 32x32
 - `5`: フォント `2` に日本語を足したもの — 半角セル 12x16、全角 24x16

日本語を表示できるのは `3`・`4`・`5` です。全角文字は TFB の 2 セルを占めるので、
`tulip.tfb_str(x,y)` はどちらのセルからでも同じ文字を返します。それ以外
（スクロール、ANSI コード、エディタ）は均一なセルのグリッドの上でそのまま動きます。
`4` は 32 ドットの別フォントではなく `3` を 2 倍化したものです。これにより半角と
全角の 1:2 の比率が正確に保たれます。

`5` はフォント `2` のコンソールに日本語を足したものです。セルは 12x16 のまま、桁数も
そのままで、CP437 で表せるもの（英数字、罫線、アクセント付き文字）は引き続き 12x16
フォントから描かれます。つまり英文の行はフォント `2` と `5` でまったく同じに見えます。
日本語だけが日本語フォントから、本来の 16x16 のまま、2 セル分の 24x16 の枠の中央に
置かれます。1 列おきに引き伸ばして 24 ドット幅にはしません。全角の日本語は正方形が
前提で、1.5 倍に広げると漢字の縦画の一部だけが太くなってしまうからです。
描くときに太らせています。日本語フォントの線が 1px、隣に並ぶ 12x16 欧文が 2px なので、
そのままでは日本語だけ一段薄く見えるからです。太らせ方は、各ストロークを右へ 1px
伸ばす、ただしすぐ右隣に別のストロークがある場合は伸ばさない、というものです。16px の
込み入った漢字はストローク同士の間隔が 1px しかなく、そこを塗ってしまうと 電 や 器 が
塊になってしまいます。その代わり日本語の字間が少し広くなりますが、引き換えに、日本語を
表示し始めてもコンソールのサイズが変わらなくなります。

日本語を見るために手動でフォントを切り替える必要はありません。CP437 のフォントでは
どれも描けない文字を初めて表示しようとしたとき、コンソールは今のセルサイズに合う
日本語フォントへ自動で切り替わります。フォント `2` からはフォント `5`、それ以外からは
フォント `3` です。合うものがある場合は画面上の何も動きません。これが特に効くのが ssh
セッションで、相手には接続時に桁数を伝えてあるため、コンソールが黙って桁数を変えると
以降の行のレイアウトがすべて崩れてしまいます。自分で `tulip.tfb_font()` を呼ぶと、
そのセッションでは以降この自動切り替えは行われません（明示的に選んだフォントを勝手に
変えることはしません）。

TFB は高速なテキスト描画のための文字プレーンです。可視の行数・列数は選択したフォントサイズによって変わります。前景・背景それぞれ 256 の ANSI カラーに対応し、書式指定もできます。TFB はテキストエディタと Python の REPL が使っています。

```python
# テキストフレームバッファ（TFB）に文字列を設定 / 文字や書式を取得します
# （フォント 0 でのデフォルトのジオメトリは 128x50。他の TFB フォントサイズでは変わります）
# format には反転（0x80）、下線（0x40）、点滅（0x20）、太字（0x10）の ANSI コードを指定します
# fg 色はパレットインデックス 0-255。bg 色も同様です
# なお REPL とエディタは TFB を使っています
tulip.tfb_str(x,y, "string", [format], [fg], [bg])
(char, format, fg, bg) = tulip.tfb_str(x,y)

# ANSI の色と書式のコードには便利関数があります
print(tulip.Colors.LIGHT_RED + "this is red " + tulip.Colors.GREEN + tulip.Colors.INVERSE + " and then green inverse")
# ANSI の書式をリセットするには
print(tulip.Colors.DEFAULT)

# Tulip の REPL は ANSI の 256 色モードにも対応しています
print(tulip.ansi_fg(56))

# TFB を停止・開始することもできます。画面の内容はメモリ上に保持され、読み書きも可能です
tulip.tfb_stop()
tulip.tfb_start()

# 既存の TFB を残しておきたい場合は、一時バッファに保存して呼び戻せます
tulip.tfb_save()
tulip.tfb_restore()

# コンソールはプリンタではなく端末としても駆動できます。ssh アプリがリモートシェルに
# 対して行うのがこれです。カーソル位置指定、スクロール領域、挿入と削除、代替画面、
# DEC 罫線素片が使えます。セッションは画面を「借りる」だけで、コンソールに出ていた
# 内容は開始時に退避され、終了時に戻ってきます。
tulip.term_start()
tulip.term_stop()

# セッションの開始・終了ではなく、タスクバーでの切り替えのように一時的に
# コンソールを明け渡すだけのときは False を渡します。2 つの画面が入れ替わり、
# 端末側はスクロール領域・各モード・代替画面を保ったまま待機します。
tulip.term_stop(False)      # コンソールを他に渡す
tulip.term_start(False)     # セッションに返す

# キーをどう符号化すべきか端末が伝えられた内容をビットマスクで返します。
# 1 アプリケーションカーソルキー、2 アプリケーションキーパッド、4 括弧付き貼り付け、
# 8 マウス報告。ssh.key_bytes(key, flags) はこれを見て Tulip のキーコードを
# 送信すべきバイト列に変換します。
flags = tulip.term_flags()

# 端末が相手に返すべき応答です（「お前は何か」「カーソルはどこか」への答え）。
# 送り先は端末には分からないので、セッションを回している側が回収して送り返します。
tulip.term_reply()

# 端末モードでは `\n` は列を保ったまま 1 行下がります。端末のラインフィードの
# 動作そのままで、前に `\r` を付けるのは相手側の pty の仕事です。端末モードでない
# ときのコンソールの挙動は従来どおりです。

# TFB のフォント番号を設定・取得します
# 0=8x12、1=6x8、2=12x16、3=日本語 16 ドット、4=日本語 16 ドットの 2 倍、
# 5=フォント 2 の 12x16 セルで日本語
# 日本語フォントを含まないビルドのボードでは 3・4・5 は ValueError になります。
tulip.tfb_font(x)
font_num = tulip.tfb_font()

# 日本語は準備不要です。表示しようとした時点でコンソールが、今のセルサイズに合う
# 日本語フォントへ自動で切り替わります。
print("日本語と English が混在する行。ABCdefg 0123")
tulip.tfb_font(4)   # 同じフォントで 2 倍のサイズ。Tab5 では 80x22
tulip.tfb_font(5)   # フォント 2 と同じサイズで日本語。Tab5 では 106x45

```


## スプライト
画面上に同時に最大 32 個のビットマップスプライトを表示でき、それらを格納するビットマップデータ用に 32KB を使えます。スプライトには衝突判定が組み込まれています。
スプライトはスプライトインデックス順に描画されるので、同じピクセル領域を共有する場合、スプライトインデックス 5 はインデックス 3 の上に描かれます。

```python
# PNG ファイルのデータを、スプライト RAM のメモリ位置（0-32767）に読み込みます。
# w、h、使用バイト数を返します
# アルファがあれば使用します
(w, h, bytes) = tulip.sprite_png(png_data, mem_pos)
(w, h, bytes) = tulip.sprite_png("filename.png", mem_pos)

# メモリ上のビットマップ（RGB332 のパックされたパレットインデックス）からスプライトを読み込むこともできます
# ビットマップは自分で書いたコードから作っても、bg_bitmap で背景をサンプリングしても構いません
# 自分でスプライトを生成する場合は、アルファを表すのに pal idx 0x55 を使ってください
bytes = tulip.sprite_bitmap(bitmap, mem_pos)

# スプライトを変更したり BG にコピーしたりする必要がある場合は、スプライト RAM からビットマップデータを読めます
bitmap = tulip.sprite_bitmap(mem_pos, length)

# スプライト RAM の一部を、後で使うためのスプライトハンドルのインデックスに「登録」します。
# mem_pos から始まる w,h ピクセルのスプライトデータを参照する、スプライトハンドル #12 を作ります
tulip.sprite_register(12, mem_pos, w, h)  

# スプライトを画面に描画するようオンにします
tulip.sprite_on(12)

# オフにします
tulip.sprite_off(12)

# スプライトの x,y 位置を設定します
tulip.sprite_move(12, x, y)

# 毎フレーム、そのフレームで衝突したものの一覧を更新しています
# 衝突はスキャンラインごとに（左から右、上から下へ）評価され、
# 画面に書き込まれたピクセル（ALPHA でなく、可視である必要があります）についてのみ判定されます
# 例としては world.download("collide") を参照してください
# collisions() を呼ぶと、それまでに蓄えた衝突の記録はクリアされます。
for c in tulip.collisions():
    (a,b) = c # a と b は衝突したスプライト番号です。常に a < b になります。
    # スプライト #31 を探すことで、タッチやマウスクリックがスプライトに当たったか判定できます
    if(b==31): 
        print("Touch/click on sprite %d" % (a))

# すべてのスプライト RAM をクリアし、すべてのスプライトハンドルをリセットします
tulip.sprite_clear()
```

## スプライト用の便利クラス

スプライトは `tulip_sprite_X` 系のコマンドで扱えますが、メモリと ID の管理を任せられる便利な `Sprite` クラスも用意しています。

```python
class Bullet(tulip.Sprite):
    def __init__(self, copy_from=None):
        super().__init__(copy_from=copy_from)
        self.load("bullet.png", 32, 32)
        b.on()
        b.move_to(20,20)

b = Bullet()
b.off() # オフにする
b.on() # オンにする
b.x = 1025
b.clamp() # 画面範囲内に収める
b.move() # 最新の位置に移動する
b.move_to(x,y) # x と y を設定して移動する

b2 = Bullet(copy_from=b) # b の画像データを使いつつ、新しいスプライトハンドルを作ります
b2.move_to(25,25) # こうすれば同じ画像データのスプライトを画面上に何個も置けます
```

`Player` クラスには、キーボードでスプライトを手早く動かす方法が備わっています。

```python
p = tulip.Player(speed=5) # 1 回の移動で 5px
p.load("me.png", 32, 32)
p.joy_move() # ジョイスティックの入力に応じて位置を更新します
```

`Game` クラスと `Sprite` クラスを使った本格的な例としては、`/sys/ex/` の `planet_boing` を参照してください。

## スプライトエディタ

`run('spriteedit')` は BG プレーン上に描画されるスプライトエディタです。一般的なツール（ペン、消しゴム、塗りつぶし、スポイト、直線、矩形、塗りつぶし矩形、楕円、塗りつぶし楕円、移動）、ミラー描画、オニオンスキン、アンドゥ、RGB スライダー付きの 32 色パレット、本物のスプライトによるライブプレビュー付きのアニメーションフレームを備えています。タッチ、マウス、キーボードで操作できます。Tulip CC は `/sys` の容量が足りないため同梱していません。使う場合は `spriteedit.py` を `/user` にコピーしてください。

保存先は `/user` で、フレームを上から下へ積み重ねた PNG になります。積み重ねてあるので、読み込むと各フレームがスプライト RAM 上で連続した領域になり、フレームの指定は `mem_pos` だけで済みます。

```python
(w, h, _) = tulip.sprite_png("hero.png", 0)
frame_h = 16                    # 描いたときの高さ。フレーム数は h // frame_h
tulip.sprite_register(5, 0 + frame * w * frame_h, w, frame_h)
tulip.sprite_on(5)
```

フレーム数はスプライト RAM に収まる数（64x64 なら 7、32x32 なら 31）までに制限されるので、エディタで保存したファイルは必ずこの方法で読み込めます。未保存のまま終了すると、内容は `/user/spriteedit_recover.png` に残ります。他のツールで作った幅 64 ピクセルまでの PNG も開けます。高さが幅の整数倍の画像は正方形フレームの連なりとして、それ以外は 1 フレームとして扱います。

## カメラ（Tab5 のみ）

Tab5 の前面には 2 メガピクセルのカメラ（ESP32-P4 の MIPI-CSI ポートにつながった
SC2356）があります。Tulip はこれを画面と同じ 1280x720 の RGB565 で読み出します。
Tab5 の LVGL が使う 16 ビットのレイアウトと同じなので、フレームをそのまま
`lv.image` に渡せます。カメラを開始すると、センサーの自動露出とホワイトバランスは
バックグラウンドで動き続けます。

```python
tulip.camera_start()            # センサーに電源を入れ、30 fps でストリーミングを始めます
tulip.camera_running()          # ストリーミング中なら True
tulip.camera_info()             # {'sensor': 'SC202CS', 'width': 1280, 'height': 720,
                                #  'format': 'RGB565', 'fps': 30, 'frames': 1289,
                                #  'errors': 0, 'dropped': 12, 'hflip': False, 'vflip': False, ...}
                                # dropped: 最新フレームをまだ読んでいる最中に届いたため、
                                # 読まれずに返されたフレーム数（長い camera_bg() で増えます）
                                # gain / exposure / red_balance / blue_balance: ISP の自動露出と
                                # ホワイトバランスが落ち着いた値（停止中は -1）。センサー既定値は
                                # 10 / 750 / 1000 / 1000 で、ここから動かなければ ISP 制御が
                                # 動いていない状態です（画像が暗く緑がかります。色変換の問題ではありません）
tulip.camera_stop()             # ストリーミングを止め、フレームバッファ（5.5 MB）を解放します
```

映像を手軽に見る方法は、BG 面に描くことです。フレームは Tulip の RGB332 に変換されて
BG に置かれます。これがライブプレビューで、フレームコールバックから呼べば BG が
カメラに追従します。

```python
tulip.camera_bg()                          # フレーム全体を全画面に
tulip.camera_bg(x=640, y=0, w=640, h=360)  # 右上の 1/4 に縮小して
```

`camera_frame()` はピクセルそのものを返します。引数なしなら 1280x720x2 バイトの
新しい `bytearray` を返します。`w` と `h` を渡すと最近傍法で縮小したコピーになり、
`buf` を渡すと毎回確保する代わりに手持ちのバッファ（ちょうど `w*h*2` バイト必要）に
書き込みます。結果は `cf=lv.COLOR_FORMAT.RGB565` の `lv.image_dsc_t` がそのまま
受け取れる形です。

```python
buf = bytearray(640 * 360 * 2)
tulip.camera_frame(640, 360, buf=buf)
dsc = lv.image_dsc_t({'header': {'w': 640, 'h': 360, 'cf': lv.COLOR_FORMAT.RGB565}, 'data_size': len(buf), 'data': buf})
img = lv.image(tulip.current_uiscreen().group)
img.set_src(dsc)
```

`camera_wait()` は、前回見たものより新しいフレームが届くまで（`timeout_ms`、
既定 1000 ms まで）ブロックし、そのシーケンス番号を返します。タイムアウトなら
`None` です。呼んだ時点の最新フレームではなく、すべてのフレームを順に扱いたい
ループ向けです。

```python
seq = None
while True:
    seq = tulip.camera_wait(seq)
    tulip.camera_bg(0, 0, 640, 360)
```

静止画は `camera_capture()` で撮ります。ファイル名の末尾が `.jpg` なら P4 の
ハードウェア JPEG エンコーダ（約 150 ms＋flash への書き込み）、`.png` なら lodepng
（24 ビット。遅く、フル画面で 17 秒ほど）で保存し、書き込んだバイト数を返します。
ファイル名を省くと JPEG を `bytes` で返すので、そのままアップロードや送信に使えます。

```python
tulip.camera_capture("/user/photo.jpg")            # quality の既定値は 80
tulip.camera_capture("/user/photo.jpg", quality=95)
tulip.camera_capture("/user/photo.png")
jpeg = tulip.camera_capture()                       # bytes
```

`camera_flip(hflip=, vflip=)` はセンサー側で画像を反転し、現在の
`(hflip, vflip)` を返します。設定は `camera_stop()` / `camera_start()` をまたいで
保持されます。`camera_test_pattern(True)` は被写体の代わりにセンサー内蔵の
テストパターン（左端が黒、右端が白のランプ）を流します。カメラを何かに向けなくても、
フレームが届いていること、向きとバイト順が正しいことを確かめられます。ただし色は
基準になりません。ランプも被写体と同じように ISP を通るので、自動ホワイトバランスが
色かぶり（測定した個体ではマゼンタ）に落ち着きます。`camera_test_pattern(False)` で
被写体に戻ります。

エラーは `RuntimeError`（`camera is not running`、または起動に失敗したときの
ESP-IDF のエラー名。センサーが応答しない場合など）と、サイズ・矩形・quality・
拡張子が不正なときの `ValueError` で返ります。

## マイク（Tab5 のみ）

Tab5 には内蔵マイクが 2 つあり、ES7210 ADC を通してスピーカーと同じ ESP32-P4 の
I2S バスを共有しています。この 2 つが 1 つのクロックで全二重動作するため、マイクは
**44100 Hz・16 ビット・ステレオ固定**（AMY の再生レートと同じ）で、1 回の読み出しで
両マイクが `(左, 右, 左, 右, ...)` の 16 ビットサンプルとしてインターリーブされて
得られます。録音と再生は同時に行えるので、AMY が音を出している最中でも録れます。

```python
tulip.mic_start()               # ADC を初期化して取り込み開始（既定 gain=30 dB）
tulip.mic_running()             # 取り込み中は True
tulip.mic_info()                # {'running': True, 'sample_rate': 44100, 'channels': 2,
                                #  'bits': 16, 'gain': 30, 'blocks': 512, 'available': 3840,
                                #  'capacity': 22050, 'overruns': 0, 'read_errors': 0,
                                #  'peak_left': 284, 'peak_right': 273, 'initialized': True}
                                # available/capacity: リングに溜まっているフレーム数 / その容量
                                #   （0.5 秒分）。overruns は読み出しが間に合わず捨てられた
                                #   フレーム数で、読み出しを止めれば増えるのは正常です。
tulip.mic_stop()                # 取り込みを止める（スピーカーはそのまま動きます）
```

`mic_read()` はリングからサンプルを `bytes` で取り出します（1 フレーム 4 バイト、L の次に
R、リトルエンディアン int16）。引数なしなら溜まっている分をすべて返し、リングが空の
ときは最初のブロックを最大 `timeout_ms`（既定 1000）まで待ち、タイムアウトすると `None` を
返します。`frames` で取り出す上限を指定できます。

```python
pcm = tulip.mic_read(frames=1024)        # 最大 1024 フレーム＝4096 バイト
import array
samples = array.array('h', pcm)          # 符号付き 16 ビット
left = samples[0::2]; right = samples[1::2]
```

`mic_level()` は直近ブロックの各マイクのピークを `(左, 右)` で返します（それぞれ
`0.0`〜`1.0`）。データをコピーしないので軽く、VU メーターや「誰か話しているか」判定に
使えます。

```python
while True:
    l, r = tulip.mic_level()
    tulip.bg_rect(0, 100, int(l * 300), 20, (0, 255, 0), 1)   # 簡単なレベルバー
```

`mic_gain(db)` は ADC の入力ゲイン（0〜37 dB、範囲外はクランプ）を設定して返し、
引数なしの `mic_gain()` は現在値を読むだけです。

`mic_record(seconds, filename=None, mono=False)` は `seconds`（最大 30）の間ブロックして
音声を集めます。`.wav` で終わるファイル名を渡すと完成した WAV ファイルを書き出して
バイト数を返し、ファイル名なしなら生 PCM を `bytes` で返します。`mono=True` は 2 つの
マイクを 1 チャンネルに平均します。

```python
tulip.mic_start()
tulip.mic_record(3.0, "/user/memo.wav")            # 3 秒ステレオ WAV
tulip.mic_record(3.0, "/user/memo.wav", mono=True) # 3 秒モノラル WAV
pcm = tulip.mic_record(0.5)                        # 生ステレオバイト列
tulip.mic_stop()
```

レートは固定なので、低いレートのファイル（ボイスメモや音声認識向け）が欲しいときは
Python 側でコピーを間引いてください。たとえば 3 フレームごとに取れば約 14.7 kHz です。

### マイクを AMY で鳴らす

マイクが動いている間は、その最新のブロックが AMY にも渡ります。`wave=amy.AUDIO_EXT0`
（左マイク）または `amy.AUDIO_EXT1`（右マイク）のオシレータを作ると、マイクが拾った音が
そのまま鳴ります。エンベロープもフィルタもエフェクトも、他のオシレータと同じように効き、
音量も同じく `amp`/`vel` に従います。（ESP32-S3 のボードでは AMY 自身が I2S から録った音声を
使いますが、Tab5 は音声出力を自前で行うため、代わりにサンプルを渡す形にしています。）

このオシレータを作るまでスピーカーには何も出ません。録音の邪魔にもならず、
`mic_read()` と `mic_record()` はこれまでどおり全フレームを受け取ります。

```python
tulip.mic_start()
amy.send(osc=200, wave=amy.AUDIO_EXT0, vel=1)   # 左マイクの音をそのまま
amy.send(osc=200, filter_freq=800, resonance=4, filter_type=amy.FILTER_LPF)
amy.send(osc=200, vel=0)                        # 素通しを止める
tulip.mic_stop()                                # オシレータは無音になる
```

**ハウリングに注意してください。** スピーカーはマイクから数センチしか離れていないので、
大きな音量で素通しすると発振します。`amp` は小さめにするか、ヘッドホンを使ってください。
実機で測ったところ、`amp=16` ですでに発振し始めました。

エラーは `RuntimeError`（`microphone is not running`、または起動に失敗したときの
ESP-IDF のエラー名）と、`frames`・`seconds`・拡張子が不正なときの `ValueError` で
返ります。


## microSD カード（Tab5・CoreP4X）

Tab5 と CoreP4X には microSD スロットが内蔵されています。`tulip.sd_mount()` でカードを
立ち上げて `/sd` にマウントすると、あとは通常のファイルシステムの一部として
`os` や `open()` から `/sd/...` を普通に扱えます。

```python
tulip.sd_mount()                 # /sd にマウント（4bit モード）。マウントパスを返す
tulip.sd_mounted()               # マウント中は True
import os
os.listdir("/sd")
open("/sd/hello.txt", "w").write("hi\n")
tulip.sd_info()                  # {'mount': '/sd', 'sectors': 61175808, 'sector_size': 512,
                                 #  'capacity': 31322013696, 'total': ..., 'free': ...}
tulip.sd_unmount()               # アンマウントしてカードの電源を落とす
```

`sd_mount(path="/sd", width=4, freq=None)` — Tab5 では `freq` の既定値は 20 MHz です。`width=1` は遅いものの、
4bit でカードが認識されないときの安全側フォールバックです。マウント済みの状態で
再度呼ぶと、再マウントはせず既存のマウントパスをそのまま返します。`sd_info()` は
未マウント時に `None` を返し、`capacity` はカードの生の容量、`free`/`total` は
マウントしたファイルシステムから得た値です。

`sd_mount()` の前にカードを挿入しておく必要があります。空スロットでは
`OSError("no SD card / init failed")` になります。内部では BSP の FAT マウントでは
なく MicroPython の `machine.SDCard` ブロックデバイス（ピンは CLK=43／CMD=44／
D0-3=39-42、電源は P4 内蔵 LDO チャンネル 4）を使っているため、Tulip 本体の
フラッシュファイルシステムと共存できます。

CoreP4X では、M5 純正ファームウェアと同じく SPI モード（CS=50、MOSI=7、MISO=8、
CLK=10）で動かします。SD ホストのペリフェラルは Wi-Fi アドオンとの通信に使われて
いるためです。`width` は無視され、`freq` の既定値は 10 MHz です（書き込み約
470 KB/s、読み出し約 880 KB/s）。`freq=16_000_000` にするとおよそ倍になり、
試したカードでは問題なく動きました。20 MHz は使えません。エラーにならないまま、
読んだデータがゼロになります。


## モーションセンサー / IMU（Tab5 のみ）

Tab5 には Bosch BMI270 の 6 軸 IMU（加速度センサー＋ジャイロ）が内蔵されています。
`tulip.imu()` は 1 サンプルを読み取り、6 つの float を返します。

```python
ax, ay, az, gx, gy, gz = tulip.imu()   # 加速度は g、ジャイロは度/秒
```

加速度は g 単位（静止時は重力によりいずれかの軸が約 1.0 になるので、
`sqrt(ax*ax + ay*ay + az*az)` は約 1.0）、ジャイロは度/秒（静止時はほぼ 0）です。
センサーは初回呼び出し時に立ち上がり（加速度・ジャイロとも 100 Hz、レンジは
±4 g と ±2000 dps）、以降は要求時にのみポーリングします。つまりサンプルを要求
するまで何も動きません。`frame_callback` などから好きなだけ読んで、傾きや動きの
検出に使えます。

```python
import math
ax, ay, az, _, _, _ = tulip.imu()
# 水平からの画面の傾き（ピッチ角、度）の概算
pitch = math.degrees(math.atan2(ay, math.sqrt(ax*ax + az*az)))
```

IMU にアクセスできない場合（IMU 非搭載のボードなど）、`imu()` は `RuntimeError`
を送出します。

## Gamma9001 ドラムバンク（Tab5 のみ）

Tab5 のファームウェアには AMY の TR-808 ROM サンプルセットが焼き込まれているため、
チャンネル 10 の GM ドラムシンセは何もしなくても本物の 808 キットになります。
それ以外の 136 個の Gamma9001 バンクプリセット（番号 256〜391: 909、LinnDrum、
CR-78 など）は 3.7 MB の `drums.bin` に入っており、Tab5 はこれを PSRAM に読み込みます。

```python
frames = tulip.gamma9001_load("/sd/drums.bin")
amy.send(osc=0, wave=amy.PCM, preset=256, note=60, vel=1)   # 909 のバスドラム
```

`drums.bin` は [amy](https://github.com/shorepine/amy) リポジトリで
`python3 -m amy.headers gamma9001` を実行すると `amy/build/` に生成されるので、
それをボードにコピーしてください。3.56 MB あるので microSD カードが適しています。

この関数を呼ぶまで、プリセット 256 以降はプリセット 0 にフォールバックします。
メモリも一切消費せず、他の動作にも影響しません。読み込みは 1 回だけで、2 回目の
呼び出しはバッファを差し替えずに同じフレーム数を返します（そのバッファを参照している
音がまだ鳴っている可能性があるためです）。ファイルを開けない場合は `OSError`、
サイズが違う場合は `ValueError`、PSRAM が足りない場合は `MemoryError` を送出します。

# 手伝ってもらえませんか？

私たちが考えている、協力していただけると嬉しいことです。

 * Tulip 上のタイル / マップエディタ

 [![shore pine sound systems discord](https://raw.githubusercontent.com/shorepine/tulipcc/main/docs/pics/shorepine100.png) **Discord で Tulip について語り合いましょう。**](https://discord.gg/TzBFkUb8pG)
