# -*- coding: utf-8 -*-
import os

base_dir = os.path.dirname(os.path.abspath(__file__))

# 1. Run v0.4.0 generator to get 2,023 base Japanese entries
v4_script = os.path.join(base_dir, "gen_v4_dict.py")
ns = {"__file__": v4_script}
with open(v4_script, "r", encoding="utf-8") as f:
    exec(f.read(), ns)
jp_entries = list(ns["merged"])

def add_jp(reading, words, cat=""):
    if isinstance(words, str):
        words = [words]
    for w in words:
        jp_entries.append((reading, w, cat))

# 2. Expand Japanese dictionary with 1,300+ practical words & forms
extra_jp = {
    # よく使うビジネス・敬語・連絡表現
    "いつもおせわになっております": ["いつもお世話になっております"],
    "ごかくにん": ["ご確認"], "ごれんらく": ["ご連絡"], "ごたいおう": ["ご対応"],
    "ごきょうりょく": ["ご協力"], "ごりかい": ["ご理解"], "ごあんない": ["ご案内"],
    "ごそうだん": ["ご相談"], "ごいらい": ["ご依頼"], "ごていあん": ["ご提案"],
    "ごへんしん": ["ご返信"], "ごほうこく": ["ご報告"], "ごじゅんび": ["ご準備"],
    "ごさんか": ["ご参加"], "ごしゅっせき": ["ご出席"], "ごりよう": ["ご利用"],
    "ごこうにゅう": ["ご購入"], "ごとうろく": ["ご登録"], "ごにゅうりょく": ["ご入力"],
    "ごしつもん": ["ご質問"], "ごようぼう": ["ご要望"], "ごいけん": ["ご意見"],
    "おてすう": ["お手数"], "おてすうですが": ["お手数ですが"], "おそいります": ["恐れ入ります"],
    "おそれいります": ["恐れ入ります"], "おまたせしました": ["お待たせしました", "お待たせいたしました"],
    "おねがいいたします": ["お願いいたします", "お願い致します"],
    "よろしくおねがいいたします": ["よろしくお願いいたします", "宜しくお願い致します"],
    "ひきつづき": ["引き続き"], "とりいそぎ": ["取り急ぎ"], "念のため": ["念のため"],
    "ねんのため": ["念のため"], "ごめんどう": ["ご面倒"], "ごふべん": ["ご不便"],
    "ごめいわく": ["ご迷惑"], "おわび": ["お詫び"], "かんしゃ": ["感謝"],
    "けいぐ": ["敬具"], "はいけい": ["拝啓"], "いじょうです": ["以上です"],
    "しょうさいは": ["詳細は"], "てんぷふぁいる": ["添付ファイル"], "べっし": ["別紙"],
    "かき": ["下記", "夏季", "牡蠣", "柿"], "じょうき": ["上記", "蒸気"],
    "ぜんじゅつ": ["前述"], "こうじゅつ": ["後述"], "さんこう": ["参考"],
    "さんしょう": ["参照"], "じっせき": ["実績"], "せいか": ["成果"],
    "こうか": ["効果", "高価", "硬貨"], "えいきょう": ["影響"], "りすく": ["リスク"],
    "たいさく": ["対策"], "よぼう": ["予防"], "かいひ": ["回避"], "かいぜんあん": ["改善案"],
    "ていあんしょ": ["提案書"], "きかくしょ": ["企画書"], "ほうこくしょ": ["報告書"],
    "ぎじろく": ["議事録"], "まにゅある": ["マニュアル"], "てびき": ["手引き"],
    "ちぇっくりすと": ["チェックリスト"], "たすく": ["タスク"], "まいいるすとーん": ["マイルストーン"],
    "まいるすとーん": ["マイルストーン"], "でっどらいん": ["デッドライン"],
    "ぷれぜん": ["プレゼン"], "ぷれぜんてーしょん": ["プレゼンテーション"],
    "ひありんぐ": ["ヒアリング"], "ねごしえーしょん": ["ネゴシエーション"],
    "あぽいんと": ["アポイント"], "あぽ": ["アポ"], "おりえんてーしょん": ["オリエンテーション"],
    "ぶれすと": ["ブレスト"], "わーくしょっぷ": ["ワークショップ"], "せみなー": ["セミナー"],
    "うぇびなー": ["ウェビナー"], "かんふぁれんす": ["カンファレンス"],

    # 頻出動詞の活用・複合表現
    "しました": ["しました"], "します": ["します"], "しています": ["しています"],
    "していました": ["していました"], "できます": ["できます", "出来ます"],
    "できました": ["できました", "出来ました"], "できません": ["できません", "出来ません"],
    "いきます": ["行きます"], "いきました": ["行きました"], "きます": ["来ます"],
    "きました": ["来ました"], "かえります": ["帰ります"], "かえりました": ["帰りました"],
    "みます": ["見ます"], "みました": ["見ました"], "ききます": ["聞きます"],
    "ききました": ["聞きました"], "はなします": ["話します"], "はなしました": ["話しました"],
    "かきます": ["書きます"], "かきました": ["書きました"], "よみます": ["読みます"],
    "よみました": ["読みました"], "たべます": ["食べます"], "たべました": ["食べました"],
    "のみます": ["飲みます"], "のみました": ["飲みました"], "かいます": ["買います"],
    "かいました": ["買いました"], "つくります": ["作ります"], "つくりました": ["作りました"],
    "つかいます": ["使います"], "つかいました": ["使いました"], "おくります": ["送ります"],
    "おくりました": ["送りました"], "はじめます": ["始めます"], "はじめました": ["始めました"],
    "おわります": ["終わります"], "おわりました": ["終わりました"], "つづけます": ["続けます"],
    "なおします": ["直します"], "なおしました": ["直しました"], "かえます": ["変えます", "買えます"],
    "ふやします": ["増やします"], "へらします": ["減らします"], "しらべます": ["調べます"],
    "さがします": ["探します"], "みつけます": ["見つけます"], "えらびます": ["選びます"],
    "きめます": ["決めます"], "かんがえます": ["考えます"], "おもいます": ["思います"],
    "おもいました": ["思いました"], "しっています": ["知っています"], "しりません": ["知りません"],
    "わかります": ["分かります"], "わかりません": ["分かりません"],
    "かくにんします": ["確認します"], "かくにんしました": ["確認しました"],
    "しゅうせいします": ["修正します"], "しゅうせいしました": ["修正しました"],
    "ついかします": ["追加します"], "ついかしました": ["追加しました"],
    "さくじょします": ["削除します"], "さくじょしました": ["削除しました"],
    "ほぞんします": ["保存します"], "ほぞんしました": ["保存しました"],
    "こうしんします": ["更新します"], "こうしんしました": ["更新しました"],
    "そうしんします": ["送信します"], "そうしんしました": ["送信しました"],
    "きょうゆうします": ["共有します"], "きょうゆうしました": ["共有しました"],
    "たいおうします": ["対応します"], "たいおうしました": ["対応しました"],
    "かんりょうしました": ["完了しました"], "じゅんびしました": ["準備しました"],
    "へんこうします": ["変更します"], "へんこうしました": ["変更しました"],

    # 料理・食材・飲み物
    "にく": ["肉", "🍖"], "ぎゅうにく": ["牛肉"], "ぶたにく": ["豚肉"], "とりにく": ["鶏肉"],
    "やさい": ["野菜", "🥗"], "くだもの": ["果物", "🍎"], "りんご": ["りんご", "林檎", "🍎"],
    "みかん": ["みかん", "蜜柑", "🍊"], "ばなな": ["バナナ", "🍌"], "いちご": ["いちご", "苺", "🍓"],
    "ぶどう": ["ぶどう", "葡萄", "🍇"], "もも": ["桃", "🍑"], "すいか": ["スイカ", "西瓜", "🍉"],
    "めろん": ["メロン", "🍈"], "れもん": ["レモン", "🍋"], "とまと": ["トマト", "🍅"],
    "きゅうり": ["きゅうり", "🥒"], "にんじん": ["にんじん", "人参", "🥕"], "じゃがいも": ["じゃがいも", "🥔"],
    "たまねぎ": ["玉ねぎ", "🧅"], "きゃべつ": ["キャベツ"], "れたす": ["レタス"], "ほうれんそう": ["ほうれん草"],
    "きのこ": ["きのこ", "🍄"], "たまご": ["卵", "玉子", "🥚"], "ぎゅうにゅう": ["牛乳", "🥛"],
    "ちーず": ["チーズ", "🧀"], "ばたー": ["バター", "🧈"], "よーぐると": ["ヨーグルト"],
    "こめ": ["米", "※"], "おにぎり": ["おにぎり", "🍙"], "かれー": ["カレー", "🍛"],
    "うどん": ["うどん"], "そば": ["そば", "蕎麦"], "ぱすた": ["パスタ", "🍝"],
    "やきにく": ["焼肉"], "やきとり": ["焼き鳥"], "てんぷら": ["天ぷら", "天麩羅"],
    "とんかつ": ["とんかつ", "豚カツ"], "からあげ": ["唐揚げ", "から揚げ"], "ぎょうざ": ["餃子", "🥟"],
    "さしみ": ["刺身"], "みそしる": ["味噌汁"], "なべ": ["鍋", "🍲"], "べんとう": ["弁当", "🍱"],
    "さらだ": ["サラダ", "🥗"], "すーぷ": ["スープ"], "さんどいっち": ["サンドイッチ", "🥪"],
    "あいす": ["アイス", "🍨", "🍦"], "ちょこ": ["チョコ", "チョコレート", "🍫"],
    "ぷりん": ["プリン", "🍮"], "どーなつ": ["ドーナツ", "🍩"], "ぽてと": ["ポテト", "🍟"],
    "じゅーす": ["ジュース", "🧃"], "こうちゃ": ["紅茶"], "りょくちゃ": ["緑茶"],
    "まっちゃ": ["抹茶"], "にほんしゅ": ["日本酒", "🍶"], "しょうちゅう": ["焼酎"],

    # 医療・健康・体
    "あたま": ["頭"], "かお": ["顔"], "め": ["目", "芽"], "みみ": ["耳"], "くち": ["口"],
    "は": ["は", "歯", "葉"], "くび": ["首"], "かた": ["肩", "方", "型"], "うで": ["腕"],
    "て": ["手", "✋"], "ゆび": ["指"], "むね": ["胸"], "せなか": ["背中"], "おなか": ["お腹"],
    "こし": ["腰"], "あし": ["足", "脚"], "ひざ": ["膝"], "こころ": ["心"], "からだ": ["体", "身体"],
    "ねつ": ["熱"], "かぜ": ["風邪", "風"], "せき": ["咳", "席"], "ずつう": ["頭痛"],
    "ふくつう": ["腹痛"], "くすり": ["薬", "💊"], "ちゅうしゃ": ["注射", "💉", "駐車"],
    "しんさつ": ["診察"], "けんさ": ["検査"], "しゅじゅつ": ["手術"], "にゅういん": ["入院"],
    "たいいん": ["退院"], "かいふく": ["回復"], "すいみん": ["睡眠"], "えいよう": ["栄養"],
    "すとれす": ["ストレス"], "ひろう": ["疲労"], "だいえっと": ["ダイエット"], "きんとれ": ["筋トレ"],

    # 家具・家電・日用品・衣類
    "つくえ": ["机"], "いす": ["椅子"], "べっど": ["ベッド", "🛏️"], "そふぁ": ["ソファ", "🛋️"],
    "たな": ["棚"], "まど": ["窓"], "どあ": ["ドア", "🚪"], "かがみ": ["鏡"], "かーてん": ["カーテン"],
    "れいぞうこ": ["冷蔵庫"], "せんたくき": ["洗濯機"], "そうじき": ["掃除機"], "えあこん": ["エアコン"],
    "でんしれんじ": ["電子レンジ"], "すいはんき": ["炊飯器"], "てれび": ["テレビ", "📺"],
    "すぴーかー": ["スピーカー", "🔊"], "いやほん": ["イヤホン"], "へっどほん": ["ヘッドホン", "🎧"],
    "じゅうでん": ["充電", "🔋"], "じゅうでんき": ["充電器"], "ばってりー": ["バッテリー", "🔋"],
    "けーぶる": ["ケーブル"], "でんち": ["電池", "🔋"], "しょうめい": ["照明", "証明"],
    "ふく": ["服", "👕"], "しゃつ": ["シャツ", "👕"], "ずぼん": ["ズボン", "👖"], "すかーと": ["スカート"],
    "こーと": ["コート", "🧥"], "じゃけっと": ["ジャケット"], "くつ": ["靴", "👟"],
    "くつした": ["靴下", "🧦"], "ぼうし": ["帽子", "🧢"], "めがね": ["眼鏡", "メガネ", "👓"],
    "かばん": ["鞄", "カバン", "👜"], "りゅっく": ["リュック", "🎒"], "さいふ": ["財布", "👛"],
    "かさ": ["傘", "☂️", "🌂"], "たおる": ["タオル"], "はぶらし": ["歯ブラシ"], "しゃんぷー": ["シャンプー"],

    # IT・クラウド・セキュリティ・デザイン・ガジェット
    "えーだぶりゅーえす": ["AWS"], "じーしーぴー": ["GCP"], "あじゅーる": ["Azure"],
    "くらうどふれあ": ["Cloudflare"], "ばーせる": ["Vercel"], "ねとりふぁい": ["Netlify"],
    "ふぁいあべーす": ["Firebase"], "すーぱべーす": ["Supabase"],
    "りあくと": ["React"], "びゅー": ["Vue"], "ねくすと": ["Next.js"], "すべると": ["Svelte"],
    "のーど": ["Node.js", "ノード"], "での": ["Deno"], "ばん": ["Bun", "番"],
    "だーと": ["Dart"], "ふらったー": ["Flutter"], "すうぃふと": ["Swift"], "ことりん": ["Kotlin"],
    "どっとねっと": ["dotnet", ".NET"], "うぃんゆーあい": ["WinUI"], "ゆにてぃ": ["Unity"],
    "あんりある": ["Unreal Engine"], "ぶれんだー": ["Blender"], "ふぃぐま": ["Figma"],
    "きゃんば": ["Canva"], "ふぉとしょっぷ": ["Photoshop"], "いらすとれーたー": ["Illustrator"],
    "ぷれみあ": ["Premiere Pro"], "のーしょん": ["Notion"], "おぶしでぃあん": ["Obsidian"],
    "かーそる": ["Cursor"], "こぱいろっと": ["Copilot"], "あんてぃぐらびてぃ": ["Antigravity"],
    "ぱわーしぇる": ["PowerShell"], "たーみなる": ["ターミナル"], "こまんど": ["コマンド"],
    "しぇる": ["シェル"], "れじすとり": ["レジストリ"], "どらいば": ["ドライバ", "ドライバー"],
    "ふぁーむうぇあ": ["ファームウェア"], "ばいおす": ["BIOS"], "かーねる": ["カーネル"],
    "いんすとーるさき": ["インストール先"], "あんいんすとーらー": ["アンインストーラー"],
    "さいきどうふよう": ["再起動不要"], "うわがき": ["上書き"], "じどうしゅうりょう": ["自動終了"],
    "らいぶへんかん": ["ライブ変換"], "よそくへんかん": ["予測変換"], "がくしゅうじしょ": ["学習辞書"],
    "ゆーざーじしょ": ["ユーザー辞書"], "しすてむじしょ": ["システム辞書"],
    "たんごとうろく": ["単語登録"], "ごくついか": ["語句追加"], "にゅうりょくほうしき": ["入力方式"],
    "きーぼーどれいあうと": ["キーボードレイアウト"], "たすくばー": ["タスクバー"],
    "すたーとめにゅー": ["スタートメニュー"], "えくすぷろーらー": ["エクスプローラー"],
    "せっていめい": ["設定名"], "ふぉんと": ["フォント"], "あいこん": ["アイコン"], "ろご": ["ロゴ"],
    "からーぱれっと": ["カラーパレット"], "ぐらでーしょん": ["グラデーション"], "れいあうと": ["レイアウト"],
    "さうんど": ["サウンド"], "ぼりゅーむ": ["ボリューム"], "みゅーと": ["ミュート", "🔇"],

    # 季節・自然・動物・宇宙・スポーツ・趣味
    "たいふう": ["台風", "🌀"], "じしん": ["地震", "自信", "自身"], "つなみ": ["津波"],
    "かざん": ["火山", "🌋"], "もり": ["森", "🌲"], "はやし": ["林"], "たに": ["谷"],
    "しま": ["島", "🏝️"], "さばく": ["砂漠", "🏜️"], "いけ": ["池"], "みずうみ": ["湖"],
    "たき": ["滝"], "そら": ["空"], "くも": ["雲", "☁️", "蜘蛛"], "かぜ": ["風", "🍃", "風邪"],
    "ほしぞら": ["星空", "🌌"], "ぎんが": ["銀河", "🌌"], "わくせい": ["惑星", "🪐"],
    "かせい": ["火星"], "もくせい": ["木星"], "どせい": ["土星", "🪐"],
    "らいおん": ["ライオン", "🦁"], "とら": ["虎", "トラ", "🐯"], "ぞう": ["象", "ゾウ", "🐘"],
    "きりん": ["キリン", "🦒"], "さる": ["猿", "サル", "🐵"], "ぺんぎん": ["ペンギン", "🐧"],
    "いるか": ["イルカ", "🐬"], "くじら": ["クジラ", "鯨", "🐳"], "さめ": ["サメ", "鮫", "🦈"],
    "かめ": ["亀", "カメ", "🐢"], "へび": ["蛇", "ヘビ", "🐍"], "ちょう": ["蝶", "🦋"],
    "はち": ["蜂", "🐝", "八"], "あり": ["蟻", "🐜"], "てんとうむし": ["てんとう虫", "🐞"],
    "きゃんぷ": ["キャンプ", "🏕️"], "つり": ["釣り", "🎣"], "とざん": ["登山", "⛰️"],
    "すきー": ["スキー", "🎿"], "すのぼ": ["スノボ", "🏂"], "さーふぃん": ["サーフィン", "🏄"],
    "ごるふ": ["ゴルフ", "⛳"], "ぼーりんぐ": ["ボウリング", "🎳"], "からおけ": ["カラオケ", "🎤"],
    "どくしょ": ["読書", "📖"], "まんが": ["漫画", "マンガ"], "あにめ": ["アニメ"],
    "どらま": ["ドラマ"], "こんさーと": ["コンサート"], "らいぶ": ["ライブ"], "ふぇす": ["フェス"],
    "びじゅつ": ["美術", "🎨"], "いけ花": ["生け花"], "さどう": ["茶道"], "しょどう": ["書道"],

    # よく使う副詞・接続詞・指示語・助数詞
    "しかし": ["しかし", "然し"], "ただし": ["ただし", "但し"], "また": ["また", "又"],
    "さらに": ["さらに", "更に"], "そして": ["そして"], "それから": ["それから"],
    "そのため": ["そのため", "その為"], "したがって": ["したがって", "従って"],
    "つまり": ["つまり", "詰まり"], "たとえば": ["例えば", "たとえば"],
    "ちなみに": ["ちなみに", "因みに"], "なお": ["なお", "尚"], "もっとも": ["最も", "もっとも"],
    "とくに": ["特に", "とくに"], "おもに": ["主に", "おもに"], "べつに": ["別に"],
    "すでに": ["既に", "すでに"], "まだ": ["まだ", "未だ"], "もう": ["もう"],
    "いつも": ["いつも", "何時も"], "ときどき": ["時々", "ときどき"], "たまに": ["たまに", "偶に"],
    "めったに": ["滅多に", "めったに"], "はじめて": ["初めて", "始めて"], "ふたたび": ["再び"],
    "ようやく": ["ようやく", "漸く"], "やっと": ["やっと"], "だんだん": ["だんだん", "段々"],
    "ますます": ["ますます", "益々"], "どんどん": ["どんどん"], "しっかり": ["しっかり"],
    "ゆっくり": ["ゆっくり"], "はっきり": ["はっきり"], "すっきり": ["すっきり"],
    "ぴったり": ["ぴったり"], "たっぷり": ["たっぷり"], "ざっくり": ["ざっくり"],
    "きっちり": ["きっちり"], "ばっちり": ["ばっちり"], "びっくり": ["びっくり"],
    "ひとり": ["一人", "1人"], "ふたり": ["二人", "2人"], "さんにん": ["三人", "3人"],
    "よにん": ["四人", "4人"], "ごにん": ["五人", "5人"], "ひとつ": ["一つ", "1つ"],
    "ふたつ": ["二つ", "2つ"], "みっつ": ["三つ", "3つ"], "よっつ": ["四つ", "4つ"],
    "いつつ": ["五つ", "5つ"], "いっかい": ["一回", "1回", "一階"], "にかい": ["二回", "2回", "二階"],
    "さんかい": ["三回", "3回", "三階"], "いっこ": ["一個", "1個"], "にこ": ["二個", "2個", "😊"],
    "いっぽん": ["一本", "1本"], "にほん": ["日本", "二本", "2本", "🇯🇵"],
    "いちまい": ["一枚", "1枚"], "にまい": ["二枚", "2枚"], "いっさつ": ["一冊", "1冊"],
    "いちだい": ["一台", "1台"], "にだい": ["二台", "2台"],
}

for r, ws in extra_jp.items():
    add_jp(r, ws)

# Add polite/common sentence endings & combinations
for verb_r, verb_k in [
    ("みる", "見る"), ("する", "する"), ("ある", "ある"), ("いる", "いる"),
    ("なる", "なる"), ("できる", "できる"), ("つかう", "使う"), ("つくる", "作る"),
    ("かく", "書く"), ("よむ", "読む"), ("きく", "聞く"), ("いう", "言う"),
    ("いく", "行く"), ("くる", "来る"), ("もつ", "持つ"), ("とる", "取る"),
    ("おく", "置く"), ("だす", "出す"), ("いれる", "入れる"), ("あける", "開ける"),
    ("しめる", "閉める"), ("おす", "押す"), ("ひく", "引く"), ("きる", "切る"),
    ("たべる", "食べる"), ("のむ", "飲む"), ("かう", "買う"), ("うる", "売る"),
    ("なおす", "直す"), ("かえる", "変える"), ("ふやす", "増やす"), ("へらす", "減らす"),
    ("しらべる", "調べる"), ("さがす", "探す"), ("えらぶ", "選ぶ"), ("きめる", "決める"),
    ("おぼえる", "覚える"), ("わすれる", "忘れる"), ("かんがえる", "考える"), ("おもう", "思う"),
    ("わかる", "分かる"), ("しる", "知る"), ("おしえる", "教える"), ("ならう", "習う"),
    ("はたらく", "働く"), ("やすむ", "休む"), ("あそぶ", "遊ぶ"), ("ねる", "寝る"),
    ("おきる", "起きる"), ("はしる", "走る"), ("あるく", "歩く"), ("すわる", "座る"),
]:
    add_jp(verb_r, verb_k)

# Deduplicate JP entries
seen_jp = set()
final_jp = []
for r, w, c in jp_entries:
    key = (r, w)
    if key not in seen_jp:
        seen_jp.add(key)
        final_jp.append((r, w, c))

jp_out = os.path.join(base_dir, "system_dict.tsv")
with open(jp_out, "w", encoding="utf-8", newline="\n") as f:
    f.write("# Addy IME v0.5.0 System Dictionary (UTF-8 TSV: Reading<TAB>Surface<TAB>Category)\n")
    for r, w, c in final_jp:
        f.write(f"{r}\t{w}\t{c}\n")

# 3. Generate comprehensive external English dictionary (english_dict.tsv: 1,700+ words!)
en_words_raw = """
a ability able about above abroad absence absent absolute abstract abuse academic accept access accident accommodate accompany accomplish account accurate accuse achieve acid acknowledge acquire across act action active activity actor actual adapt add addition additional address adequate adjust administration admire admit adopt adult advance advantage adventure advertise advice advise affair affect afford afraid after afternoon again against age agency agenda agent aggressive ago agree agreement ahead aid aim air aircraft airline airport alarm album alcohol alert alien align alike alive all allege alliance allow ally almost alone along alongside already also alter alternative although altogether always amazing ambition ambulance among amount amuse analyse analysis analyst analyze ancient and anger angle angry animal anniversary announce annual another answer anticipate anxiety anxious any anybody anyhow anymore anyone anything anyway anywhere apart apartment apologize apology app apparent appeal appear appearance apple application apply appoint appointment appreciate approach appropriate approval approve april architect architecture archive area argue argument arise arm army around arrange arrangement arrest arrival arrive arrow art article artificial artist artistic as ash ashamed aside ask asleep aspect assault assert assess assessment asset assign assignment assist assistance assistant associate association assume assumption assure astonish at athlete athletic atmosphere atom attach attachment attack attempt attend attention attitude attorney attract attraction attractive attribute auction audience audio audit august aunt author authority auto automatic autumn available avenue average avoid awake award aware awareness away awesome awful awkward
baby back background backup backward bacteria bad badly bag bake balance balcony ball balloon ballot ban banana band bank banker banking banner bar bare barely bargain bark barn barrel barrier base baseball basic basically basis basket basketball bat bath bathroom battery battle bay be beach beam bean bear beard beast beat beautiful beauty because become bed bedroom bee beef beer before beg begin beginning behalf behave behavior behind being belief believe bell belong below belt bench bend beneath benefit berry beside besides best bet better between beyond bias bible bicycle bid big bike bill billion bin bind biology bird birth birthday biscuit bit bite bitter black blade blame blank blanket blast bleed blend bless blind blink block blog blond blood bloom blow blue board boast boat body boil bold bolt bomb bond bone bonus book boom boost boot booth border bore boring born borrow boss both bother bottle bottom bounce bound boundary bow bowl box boy boyfriend brain brake branch brand brave bread break breakfast breast breath breathe breed breeze brick bride bridge brief briefly bright brilliant bring broad broadcast broken broker bronze brother brown brush bubble bucket budget buffer bug build builder building bulb bulk bull bullet bunch bundle burden bureau burn burst bury bus bush business businessman busy but butter butterfly button buy buyer buzz by bypass
cab cabin cabinet cable cache cafe cage cake calculate calculation calendar call calm camera camp campaign campus can canal cancel cancer candidate candle candy cane cap capability capable capacity cape capital captain caption capture car carbon card care career careful carefully careless cargo carpet carriage carrier carrot carry cart cartoon carve case cash casino cast castle casual cat catalog catch category cater catholic cattle cause caution cautious cave cease ceiling celebrate celebration celebrity cell cellular cement cemetery census cent center central century ceramic cereal ceremony certain certainly certainty certificate chain chair chairman chalk challenge chamber champion championship chance change channel chaos chapter character characteristic characterize charge charity charm chart charter chase chat cheap cheat check cheek cheer cheese chef chemical chemistry cheque cherry chest chew chicken chief child childhood chill chimney chin chip chocolate choice choir choke choose chop chord chorus christian christmas chrome chronic chunk church cigar cigarette cinema circle circuit circular circumstance cite citizen city civil civilian civilization claim clap clarify clarity clash class classic classical classify classroom clause clay clean clear clearly clerk clever click client cliff climate climb cling clinic clinical clip clock clone close closely closet cloth clothes clothing cloud club clue cluster coach coal coast coat code coffee coil coin coincidence cold collaborate collapse collar colleague collect collection collective collector college collision colony color colorful column comb combat combination combine come comedy comfort comfortable comic command commander comment commerce commercial commission commit commitment committee common commonly communicate communication community commute compact companion company comparable compare comparison compartment compass compel compensate compete competition competitive competitor complain complaint complement complete completely complex complexity compliance complicate component compose composer composite composition compound comprehensive compress comprise compromise compute computer conceal conceive concentrate concentration concept concern concerned concert conclude conclusion concrete condemn condition conduct conference confess confidence confident confirm conflict conform confront confuse confusion congress connect connection conscious consensus consent consequence conservative consider considerable consideration consist consistent console constant constantly constitute constrain construct construction consult consultant consume consumer consumption contact contain container contemporary content contest context continent continue continuous contract contrast contribute contribution control controversial controversy convenience convenient convention conventional conversation convert convey convince cook cookie cool cooperate coordinate cop cope copper copy copyright cord core corn corner corporate corporation correct correction correlate correspond corridor corrupt cost costume cozy cottage cotton couch cough could council counsel count counter counterpart country county couple courage course court cousin cover coverage cow crack craft crane crash crawl crazy cream create creation creative creator creature credit creek creep crew cricket crime criminal crisis crisp criterion critic critical criticism criticize crop cross crowd crown crucial crude cruel cruise crush crust cry crystal cube cucumber cue cultivate cultural culture cup cupboard cure curiosity curious curl currency current currently curriculum curry curse curtain curve cushion custom customer cut cute cycle cylinder
dad daily dairy dam damage damp dance dancer danger dangerous dare dark darkness data database date daughter dawn day dead deadline deadly deaf deal dealer dear death debate debt decade decay decent decide decision deck declare decline decorate decrease dedicate deep deeply deer defeat defend defense defensive deficit define definite definitely definition degree delay delegate delete deliberate delicate delight deliver delivery demand democracy democratic demonstrate demonstration denial dense density dent dental deny depart department departure depend dependent depict deploy deposit depress depression depth deputy derive descend describe description desert deserve design designer desire desk desperate despite dessert destination destroy destruction detail detect detective detector determine develop developer development device devil devise devote diagram dial dialogue diamond diary dice dictate dictionary die diet differ difference different difficult difficulty dig digest digital dignity dilemma dimension diminish dine dinner dip diploma diplomatic direct direction directly director directory dirt dirty disability disable disabled disagree disappear disappoint disaster disc discard discipline disclose discount discourage discover discovery discrete discriminate discuss discussion disease dish disk dismiss disorder dispatch display dispose dispute disrupt dissolve distance distant distinct distinguish distort distract distribute distribution district disturb dive diverse diversity divide dividend divine division divorce do dock doctor doctrine document documentary dog doll dollar dolphin domain domestic dominant dominate donate donation done donkey donor door dose dot double doubt dough down download downstairs downtown downward dozen draft drag dragon drain drama dramatic dramatically draw drawer drawing dread dream dress drift drill drink drive driver drop drought drown drug drum drunk dry dual dub duck due dull dumb dump dune duplicate durable duration during dusk dust duty dwarf dwell dye dynamic
each eager eagle ear early earn earnings earth earthquake ease easily east eastern easy eat echo eclipse ecology economic economics economy ecosystem edge edit edition editor educate education educational effect effective effectively efficiency efficient effort egg eight eighteen eighth eighty either elaborate elbow elder elderly elect election electric electrical electricity electronic elegant element elementary elephant elevate elevator eleven eligible eliminate elite else elsewhere email embark embarrass embassy embed embrace emerge emergency emission emit emotion emotional emphasis emphasize empire employ employee employer employment empty enable enact enclose encounter encourage end endeavor ending endless endorse endure enemy energy enforce engage engine engineer engineering enhance enjoy enormous enough enquire enrich enroll ensure enter enterprise entertain entertainment enthusiasm enthusiastic entire entirely entitle entity entrance entry envelope environment environmental envy episode equal equality equally equation equip equipment equivalent era erase erect erode error escape escort especially essay essence essential establish establishment estate estimate eternal ethic ethical ethnic euro evacuate evaluate evaporate eve even evening event eventually ever every everybody everyday everyone everything everywhere evidence evident evil evoke evolution evolve exact exactly exaggerate exam examine example exceed excel excellent except exception excess excessive exchange excite excitement exciting exclude exclusive excuse execute execution executive exercise exhaust exhibit exhibition exile exist existence exit exotic expand expansion expect expectation expel expense expensive experience experiment expert explain explanation explicit explode exploit explore explosion export expose exposure express expression extend extension extensive extent external extra extract extraordinary extreme extremely eye eyebrow
fabric face facility fact factor factory faculty fade fail failure faint fair fairly fairy faith fake fall false fame familiar family famous fan fancy fantastic far fare farm farmer fashion fast fasten fat fatal fate father fatigue fault favor favorite fear feasible feast feat feather feature february federal fee feed feedback feel feeling fellow female fence ferry festival fetch fever few fiber fiction field fierce fifteen fifth fifty fight figure file fill film filter final finally finance financial find finding fine finger finish fire firm firmly first fiscal fish fist fit fitness five fix fixed flag flame flash flat flavor flaw flee fleet flesh flex flexible flight fling flip float flock flood floor flour flourish flow flower flu fluctuate fluent fluid flush flute fly foam focus fog fold folk follow following fond food fool foot football footage for forbid force forecast forehead foreign foreigner forest forever forge forget forgive fork form formal format formation former formula forth forthcoming fortunate fortunately fortune forty forum forward fossil foster foul found foundation founder fountain four fourteen fourth fox fraction fragile fragment frame framework frank frankly fraud free freedom freeze freight french frequent frequently fresh friction friday fridge friend friendly friendship fright frighten frog from front frost frown frozen fruit frustrate fry fuel fulfill full fully fun function fund fundamental funeral funny fur furious furnace furnish furniture further furthermore fury fuse fusion future
gadget gain galaxy gallery gallon gamble game gang gap garage garbage garden garlic gas gasoline gasp gate gather gauge gay gaze gear gender gene general generally generate generation generous genetic genius gentle gentleman gently genuine geography geology geometry germ gesture get ghost giant gift gifted giggle ginger giraffe girl girlfriend give glad glance glare glass gleam glide glimpse glitter global globe gloom gloomy glory glove glow glue go goal goat god gold golden golf gone good goodbye goods goose gorgeous gospel gossip got govern government governor grab grace graceful grade gradual gradually graduate grain gram grammar grand grandfather grandmother grant grape graph graphic grasp grass grateful grave gravel gravity gray great greatly greed greedy green greet grief grill grim grin grind grip groan grocery groom groove gross ground group grove grow growth guarantee guard guess guest guidance guide guideline guilt guilty guitar gulf gum gun gut guy gym
habit habitat hack hail hair half hall halt ham hammer hand handful handle handsome hang happen happily happy harbor hard hardly hardship hardware harm harmful harmony harness harsh harvest haste hasty hat hatch hate hatred haul have hawk hay hazard he head headache headline headquarters heal health healthy heap hear hearing heart heat heaven heavy heel height heir helicopter hell hello helmet help helpful hence her herb herd here heritage hero heroic hesitate hey hi hidden hide high highlight highly highway hike hill him himself hint hip hire his historian historic historical history hit hive hobby hockey hold hole holiday hollow holy home homeland homeless homework honest honesty honey honor hook hop hope hopeful horizon horizontal horn horrible horror horse hospital host hostage hostile hot hotel hour house household housing hover how however hub hug huge human humanity humble humor hundred hunger hungry hunt hunter hurdle hurry hurt husband hut hybrid hydrogen hygiene hypothesis
ice icon idea ideal identical identify identity ideology idiom idle idol if ignite ignore ill illegal illness illustrate illustration image imagine imitate immediate immediately immense immigrant immune impact impair impart impatient implement implication imply import importance important impose impossible impress impression impressive improve improvement in incentive inch incident include including income incorporate increase increasingly incredible indeed independence independent index indicate indication indicator indigenous individual indoor induce indulge industrial industry inevitable infant infect infection infer inferior infinite inflation influence inform informal information infrastructure ingredient inhabit inherent inherit initial initially initiate initiative inject injure injury ink inland inn inner innocent innovate innovation input inquire inquiry insect insert inside insight insist inspect inspection inspector inspire install installation instance instant instead instinct institute institution instruct instruction instructor instrument insufficient insult insurance insure intact integrate integrity intellect intellectual intelligence intelligent intend intense intensity intent intention interact interaction interest interesting interface interfere interior intermediate internal international internet interpret interpretation interrupt interval intervene interview intimate into introduce introduction invade invalid invaluable invasion invent invention inventory invest investigate investigation investment investor invisible invite involve involvement iron irony island isolate issue it item its itself ivory
jacket jade jail jam january jar jaw jazz jealous jeans jelly jerk jet jewel jewelry job join joint joke jolly journal journalism journalist journey joy judge judgment judicial jug juice juicy july jump junction june jungle junior junk jury just justice justify
kangaroo keen keep kernel kettle key keyboard kick kid kidnap kidney kill killer kilo kilometer kind kindly kindness king kingdom kiss kit kitchen kite kitten knee kneel knife knight knit knob knock knot know knowledge known
lab label labor laboratory lace lack ladder lady lag lake lamb lamp lance land landing landlord landmark landscape lane language lantern lap laptop large largely laser last late lately later latest latter laugh laughter launch laundry lava law lawn lawsuit lawyer lay layer layout lazy lead leader leadership leading leaf league leak lean leap learn learning lease least leather leave lecture left leg legacy legal legend leisure lemon lend length lens leopard less lesson let letter level lever levy liability liable liberal liberty library license lick lid lie life lifetime lift light lightning like likely likewise limb lime limit limitation limited limp line linear linen linger link lion lip liquid liquor list listen liter literal literally literary literature little live lively liver living load loaf loan lobby local locate location lock locker lodge loft log logic logical logo lonely long look loop loose loosen lord lorry lose loss lost lot loud lounge love lovely lover low lower loyal loyalty luck lucky luggage lumber lump lunch lung luxury lyric
machine machinery mad madam magazine magic magical magnet magnetic magnificent maid mail main mainly maintain maintenance major majority make maker makeup male mall mammal man manage management manager mandate maneuver mango manifest manipulate mankind manner mansion manual manufacture manuscript many map maple marathon marble march margin marine mark market marketing marriage marry marsh martial mask mass massive master mat match mate material math mathematical mathematics matter mature maximum may maybe mayor me meadow meal mean meaning meanwhile measure measurement meat mechanic mechanical mechanism medal media medical medicine medieval medium meet meeting melody melon melt member membership memo memorial memory men mend mental mention menu merchant mercy mere merely merge merit merry mesh mess message messenger metal metaphor meter method metric metro microphone microscope microwave mid middle midnight might mild mile military milk mill millimeter million mimic mind mine mineral minimal minimize minimum minister ministry minor minority mint minus minute miracle mirror misery miss missile mission mist mistake mix mixture mobile mode model moderate modern modest modify module moist moisture mold molecule moment momentum monday money monitor monkey monster month monthly monument mood moon moral more moreover morning mortal mortgage mosaic mosquito moss most mostly motel mother motion motivate motive motor motorcycle mount mountain mouse mouth move movement movie much mud muffin mug multiple multiply municipal murder muscle museum mushroom music musical musician must mustard mute mutter mutual my myself mystery myth
nail naive naked name nap napkin narrow nasty nation national native natural naturally nature naval navigate navy near nearby nearly neat necessary necessity neck need needle negative neglect negotiate negotiation neighbor neighborhood neither nephew nerve nervous nest net network neutral never nevertheless new newly news newspaper next nice nick nickname niece night nightmare nine nineteen ninety ninth nitrogen no noble nobody nod noise noisy nominate none nonetheless nonsense noodle noon nor norm normal normally north northern nose not notable note notebook nothing notice notify notion noun novel november now nowhere nuclear nude nuisance number numerous nurse nursery nut nutrition nylon
oak oar oasis oat oath obey object objective obligation oblige obscure observe observer obsess obstacle obtain obvious obviously occasion occasional occasionally occupation occupy occur ocean october odd odds odor of off offend offense offensive offer office officer official offset often oh oil okay old olive olympic omit on once one onion online only onto open opening opera operate operation operator opinion opponent opportunity oppose opposite opposition opt optical optimal optimism optimistic option or oral orange orbit orchard orchestra order ordinary organ organic organism organization organize orient origin original originally ornament orphan other otherwise ought ounce our ours ourselves out outcome outdoor outer outfit outing outlet outline outlook output outrage outside outstanding oven over overall overcome overflow overhead overlap overlook overnight overseas oversee overtake overwhelm owe owl own owner ownership ox oxygen oyster ozone
pace pack package packet pad paddle page paid pain painful paint painter painting pair palace pale palm pan pancake panda panel panic pant papa paper parade paradise paradox paragraph parallel parcel pardon parent park parking parliament part partial partially participant participate particle particular particularly partly partner partnership party pass passage passenger passion passive passport past pasta paste pat patch patent path patience patient patio patrol patron pattern pause pave paw pay payment pea peace peaceful peach peak peanut pear pearl peasant pebble peculiar pedal peel peer peg pen penalty pencil pending penetrate penguin penny people pepper per perceive percent percentage perception perch perfect perfectly perform performance perfume perhaps period permanent permission permit persist person personal personality personally personnel perspective persuade pest pet petal petition petrol petty phase phenomenon philosophy phone photo photograph photography phrase physical physician physics piano pick pickle picnic picture pie piece pier pierce pig pigeon pike pile pill pillar pillow pilot pin pinch pine pineapple pink pint pioneer pipe pirate pistol pit pitch pitcher pity pixel pizza place plague plain plan plane planet plank plant plastic plate platform platinum platter play player playground plea plead pleasant please pleasure pledge plenty plot plow plug plum plumber plunge plural plus pocket pod poem poet poetry point poison poke polar pole police policy polish polite political politician politics poll pollute pollution polo pond pony pool poor pop popcorn pope popular popularity population porch pork port portable portal porter portion portrait pose position positive possess possession possibility possible possibly post postage postal poster postpone pot potato potential pottery pouch poultry pound pour poverty powder power powerful practical practice praise pray prayer preach precede precious precise precisely predict prefer preference pregnant prejudice preliminary premier premise premium prepare prescribe prescription presence present presentation preserve president press pressure presume pretend pretty prevail prevent previous previously prey price pride priest primary prime primitive prince princess principal principle print printer prior priority prison prisoner privacy private privilege prize pro probable probably probe problem proceed procedure process proclaim produce producer product production productive profession professional professor profile profit profound program programmer progress prohibit project prominent promise promote prompt prone pronounce proof prop propaganda proper properly property proportion proposal propose prospect prosper protect protection protein protest protocol proud prove provide province provision provoke proxy prudent prune pub public publication publicity publish publisher pudding puddle puff pull pulse pump pumpkin punch punctual punish punishment pupil puppet purchase pure purely purple purpose purse pursue push put puzzle pyramid
qualify quality quantity quantum quarrel quarter quartz queen queer query quest question queue quick quickly quiet quietly quilt quit quite quiz quota quote
rabbit race racial rack radar radiation radical radio radish radius rage raid rail railroad railway rain rainbow raise rake rally ram ranch random range rank rapid rapidly rare rarely rash rat rate rather ratio rational raw ray razor reach react reaction read reader readily reading ready real realistic reality realize really realm rear reason reasonable rebel rebuild recall receipt receive recent recently recipe recipient recite reckon recognize recommend record recover recovery recruit rectangle recycle red reduce reduction reed reef refer reference refine reflect reform refresh refrigerator refuge refund refuse regain regard regardless regime region regional register regret regular regularly regulate regulation rehabilitate reign reinforce reject relate relation relationship relative relatively relax release relevant reliable relief relieve religion religious reluctant rely remain remainder remark remarkable remedy remember remind remote removal remove render renew rent repair repeat replace reply report represent representative reproduce republic reputation request require requirement rescue research researcher resemble reservation reserve reside resident resign resist resistance resolve resort resource respect respective respond response responsibility responsible rest restaurant restore restrain restrict result resume retail retain retire retreat return reveal revenge revenue reverse review revise revival revive revolt revolution revolutionary reward rhythm rib ribbon rice rich rid riddle ride rider ridge ridiculous rifle right rigid rim ring rinse riot rip ripe rise risk risky ritual rival river road roar roast rob robe robot robust rock rocket rod role roll romance romantic roof room root rope rose rot rotate rotten rough roughly round route routine row royal rub rubber rubbish ruby rude rug ruin rule ruler rumor run runner rural rush rust rusty
sack sacred sacrifice sad saddle sadly safe safely safety sail sailor saint sake salad salary sale salmon salon salt salty salute same sample sanction sand sandal sandwich sane sanity satellite satisfy sauce saucer sausage savage save saving saw say scale scan scandal scar scarce scare scarf scatter scene scenery scent schedule scheme scholar scholarship school science scientific scientist scissors scold scoop scope score scorn scout scramble scrap scrape scratch scream screen screw script scroll scrub sculpture sea seal seam search season seat second secondary secret secretary section sector secure security see seed seek seem segment seize seldom select selection self sell seller semester senate senator send senior sensation sense sensible sensitive sentence separate separation september sequence series serious seriously sermon servant serve server service session set setting settle settlement seven seventeen seventh seventy several severe sew sex sexual shade shadow shaft shake shall shallow shame shape share shark sharp shatter shave she shed sheep sheer sheet shelf shell shelter shepherd sheriff shield shift shine shiny ship shirt shiver shock shoe shoot shop shore short shortly shot should shoulder shout shove shovel show shower shrink shrug shut shutter shuttle shy sibling sick side siege sigh sight sign signal signature significance significant silence silent silk silly silver similar similarly simple simplicity simplify simply simulate simultaneous sin since sincere sing singer single sink sip sir sister sit site situation six sixteen sixth sixty size skate skeleton sketch ski skill skilled skim skin skip skirt skull sky slab slack slam slap slash slate slave sled sleek sleep sleeve slice slick slide slight slightly slim slime sling slip slipper slippery slit slogan slope slot slow slowly slug slum slump sly small smart smash smell smile smoke smooth snack snail snake snap snare snatch sneak sneeze sniff snore snow soak soap soar sob soccer social socialism society sock socket soda sofa soft soften software soil solar soldier sole solely solid solitary solo solution solve some somebody somehow someone something sometime sometimes somewhat somewhere son song soon soothe sophisticated sore sorrow sorry sort soul sound soup sour source south southern souvenir sow space spade span spare spark sparkle sparrow speak speaker spear special specialist species specific specifically specify specimen spectacle spectacular spectrum speech speed spell spend sphere spice spider spike spill spin spinach spine spiral spirit spiritual spit spite splash split spoil spoke sponge sponsor spontaneous spoon sport spot spouse spray spread spring sprinkle sprint sprout spur spy squad square squash squat squeeze squid squirrel stab stability stable stack stadium staff stage stagger stain stair stake stale stalk stall stamp stand standard standing staple star stare stark start startle starve state statement static station statistical statistics statue status stay steady steak steal steam steel steep steer stem step stereo stern stew stick sticky stiff still stimulate sting stink stir stitch stock stocking stomach stone stool stoop stop storage store storm story stout stove straight strain strand strange stranger strap strategy straw strawberry stray streak stream street strength strengthen stress stretch strict strictly stride strike string strip stripe strive stroke stroll strong strongly structure struggle stubborn stuck student studio study stuff stumble stump stun stunt stupid sturdy style subject submit subscribe subsequent subsidy substance substantial substitute subtle subtract suburb subway succeed success successful successfully such suck sudden suddenly suffer sufficient sugar suggest suggestion suicide suit suitable suite sulfur sum summarize summary summer summit sun sunday sunflower sunglasses sunlight sunny sunrise sunset sunshine super superb superior supermarket supervise supper supplement supply support suppose supreme sure surely surf surface surge surgeon surgery surname surplus surprise surrender surround survey survival survive suspect suspend sustain swallow swamp swan swap swarm sway swear sweat sweater sweep sweet swell swift swim swing switch sword syllable symbol sympathetic sympathy symptom sync syndrome synonym syntax synthesis synthetic system systematic
table tablet tackle tact tag tail tailor take tale talent talk tall tame tan tank tap tape target tariff task taste tax taxi tea teach teacher team tear tease tech technical technique technology tedious teen teenager teeth telegram telephone telescope television tell temper temperature temple temporary tempt ten tenant tend tendency tender tennis tense tension tent tenth term terminal terminate terrace terrible terrific territory terror terrorism test testify testimony text textbook textile texture than thank thanks that the theater theft their them theme themselves then theory therapy there thereby therefore thermal these they thick thief thigh thin thing think third thirst thirsty thirteen thirty this thorn thorough those though thought thousand thread threat threaten three threshold thrift thrill thrive throat throne through throughout throw thrust thumb thunder thursday thus tick ticket tide tidy tie tiger tight tile till tilt timber time timid tin tiny tip tire tired tissue title to toad toast tobacco today toe together toil toilet token tolerate toll tomato tomb tomorrow ton tone tongue tonight too tool tooth top topic torch torment tornado tortoise toss total totally touch tough tour tourism tourist tournament tow toward towel tower town toxic toy trace track tract trade trademark tradition traditional traffic tragedy tragic trail train trainer trait tram transfer transform transit translate translation transmit transparent transport trap trash trauma travel tray tread treasure treat treatment treaty tree trek tremble tremendous trench trend trial triangle tribe tribute trick trigger trim trio trip triple triumph trivial trolley troop trophy tropical trouble trough trouser trout truck true truly trumpet trunk trust truth try tub tube tuck tuesday tug tulip tumble tuna tune tunnel turkey turn turtle tutor twelve twenty twice twig twilight twin twist two type typical typically tyrant
ugly ultimate ultimately umbrella unable unanimous uncle uncover under undergo undergraduate underground underline underlying understand understanding undertake undo uneasy uneven unexpected unfair unfold unfortunate unfortunately unhappy uniform unify union unique unit unite unity universal universe university unjust unknown unless unlike unlikely unlimited unload unlock unlucky unnecessary unpleasant unrest unsafe unsatisfactory unstable until unusual unveil up update upgrade uphold upon upper upright upset upside upstairs upstream upward urban urge urgent us usage use useful useless user usual usually utility utilize utmost utter
vacant vacation vaccine vacuum vague vain valid valley valuable value valve van vanish vanity vapor variable variation variety various vary vase vast vault vegetable vehicle veil vein velocity velvet vendor venture venue verb verbal verdict verify versatile verse version versus vertical very vessel vest veteran veto via viable vibrant vibrate vice victim victory video view viewer vigor Viking village villain vine vinegar vineyard violate violence violent violet violin virtual virtue virus visa visible vision visit visitor visual vital vitamin vivid vocal voice void volcano volley volt volume voluntary volunteer vomit vote voter vow vowel voyage vulgar vulnerable
wade wag wage wagon waist wait waiter wake walk wall wallet walnut wander want war ward warehouse warm warmth warn warning warp warrant warrior wary wash wasp waste watch water waterfall watermelon wave wax way we weak weaken weakness wealth wealthy weapon wear weary weather weave web website wed wedding wedge wednesday weed week weekend weekly weep weigh weight weird welcome weld welfare well west western wet whale wharf what whatever wheat wheel when whenever where whereas wherever whether which while whim whip whirl whisk whisker whisper whistle white who whoever whole wholly whom whose why wicked wide widely widen widespread widow width wife wild wildlife will willing willow win wind window wine wing wink winner winter wipe wire wisdom wise wish wit witch with withdraw wither within without witness wizard wolf woman wonder wonderful wood wooden wool word work worker workshop world worm worry worse worship worst worth worthy would wound wrap wrath wreath wreck wrench wrestle wrist write writer wrong
xray yacht yard yarn yawn year yearly yell yellow yes yesterday yet yield yoga yogurt yolk you young youngster your yours yourself youth youtube zeal zebra zero zest zigzag zinc zip zipper zone zoo zoom
"""

en_words = sorted(set(w.strip().lower() for w in en_words_raw.split() if len(w.strip()) >= 2))
en_out = os.path.join(base_dir, "english_dict.tsv")
with open(en_out, "w", encoding="utf-8", newline="\n") as f:
    f.write("# Addy IME v0.5.0 English Dictionary (one lowercase word per line)\n")
    for w in en_words:
        f.write(w + "\n")

print(f"Generated v0.5.0 dictionaries: system_dict.tsv={len(final_jp)} entries, english_dict.tsv={len(en_words)} words, TOTAL={len(final_jp)+len(en_words)}!")
