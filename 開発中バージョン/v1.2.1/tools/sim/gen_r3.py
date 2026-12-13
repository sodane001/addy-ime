"""Round-3 sentence generator: sentence patterns used in neither round 1 nor round 2.
usage: python -I gen_r3.py <out_dev.tsv> <out_hold.tsv> [n_dev=8000] [n_hold=2000] [seed=20261210] [avoid files,comma]

Scenes: diary (sequences of actions), cooking steps, directions, phone / customer service,
apology & thanks, passive / causative, experience & wish, reasons & excuses, weather & news,
times / counters (digits or kanji numerals both accepted), school & PTA notices, feelings about people.
Same 4:1 holdout partition (idx%5==4) as gen10k / gen_r2.
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen10k import *  # noqa: F401,F403
import gen10k

# ---------------------------------------------------------------- new lexicon
ACT = [V("えいがをみる", "映画を見る", "i"), V("かいものを", "買い物を", "s"), V("おちゃを", "お茶を", "s"),
       V("さんぽ", "散歩", "s"), V("ひるね", "昼寝", "s"), V("へやをそうじ", "部屋を掃除", "s"),
       V("ほんをよむ", "本を読む", "g"), V("げーむを", "ゲームを", "s"), V("しゅくだいを", "宿題を", "s"),
       V("りょうりをつくる", "料理を作る", "g"), V("ふろにはいる", "風呂に入る", "g"), V("しゃわーをあびる", "シャワーを浴びる", "i"),
       V("ごはんをたべる", "ご飯を食べる", "i"), V("てがみをかく", "手紙を書く", "g"), V("おんがくをきく", "音楽を聞く", "g"),
       V("かみをきる", "髪を切る", "g"), V("じむにいく", "ジムに行く", "y"), V("せんたくものをたたむ", "洗濯物をたたむ", "g"),
       V("にっきをかく", "日記を書く", "g"), V("はをみがく", "歯を磨く", "g")]
INGR = L("""たまねぎ:玉ねぎ にんじん:にんじん じゃがいも:じゃがいも きゃべつ:キャベツ ぶたにく:豚肉 とりにく:鶏肉
ぎゅうにく:牛肉 たまご:卵 とうふ:豆腐 だいこん:大根 ねぎ:ねぎ なす:なす ぴーまん:ピーマン きのこ:きのこ さかな:魚""")
CUT = L("""うすぎりにして:薄切りにして みじんぎりにして:みじん切りにして ひとくちだいにきって:一口大に切って
こまかくきざんで:細かく刻んで かわをむいて:皮をむいて あらって:洗って""")
COOK = L("""よわびでにます:弱火で煮ます ちゅうびでいためます:中火で炒めます なべにいれます:鍋に入れます
さらにもりつけます:皿に盛り付けます しおとこしょうをふります:塩とこしょうを振ります あぶらであげます:油で揚げます
れいぞうこでひやします:冷蔵庫で冷やします おゆでゆでます:お湯でゆでます""")
LANDMARK = L("""しんごう:信号 こうさてん:交差点 かど:角 つきあたり:突き当たり ふみきり:踏切 はし:橋 ほどうきょう:歩道橋
ぎんこう:銀行 こんびに:コンビニ ゆうびんきょく:郵便局 こうばん:交番 がそりんすたんど:ガソリンスタンド""")
ORD = L("ひとつめ:一つ目 ふたつめ:二つ目 みっつめ:三つ目 さいしょ:最初 つぎ:次")
PHONE = L("""おでんわありがとうございます:お電話ありがとうございます たんとうしゃにかわります:担当者に代わります
しょうしょうおまちください:少々お待ちください おりかえしおでんわいたします:折り返しお電話いたします
ただいませきをはずしております:ただいま席を外しております おなまえをうかがってもよろしいですか:お名前を伺ってもよろしいですか
もういちどおねがいできますか:もう一度お願いできますか でんわがとおいようです:電話が遠いようです
ごようけんをうけたまわります:ご用件を承ります るすばんでんわにいれておきます:留守番電話に入れておきます""")
APOLOGY = L("""おくれてしまって:遅れてしまって れんらくがおそくなって:連絡が遅くなって ごめいわくをおかけして:ご迷惑をおかけして
へんしんがおそくなって:返信が遅くなって おまたせして:お待たせして ごしんぱいをおかけして:ご心配をおかけして
まちがえてしまって:間違えてしまって とつぜんのれんらくで:突然の連絡で""")
APOEND = L("""もうしわけありません:申し訳ありません すみませんでした:すみませんでした ごめんなさい:ごめんなさい
たいへんしつれいいたしました:大変失礼いたしました もうしわけございません:申し訳ございません""")
MAIL_TOPIC3 = L("けいかく:計画 よてい:予定 へんしん:返信 けんとう:検討 じゅんび:準備")
THANKS = L("""せんじつは:先日は このあいだは:この間は きのうは:昨日は いつも:いつも さきほどは:先ほどは""")
THANKFOR = L("""おせわになりました:お世話になりました ありがとうございました:ありがとうございました ごちそうさまでした:ごちそうさまでした
たすかりました:助かりました おつきあいいただきありがとうございました:お付き合いいただきありがとうございました""")
PASSIVE = L("""ほめられた:褒められた しかられた:叱られた たのまれた:頼まれた さそわれた:誘われた わらわれた:笑われた
ちゅういされた:注意された きかれた:聞かれた えらばれた:選ばれた おこされた:起こされた よばれた:呼ばれた""")
CAUS = L("""やさいをたべさせた:野菜を食べさせた じゅくにかよわせている:塾に通わせている ぴあのをならわせている:ピアノを習わせている
はやくねさせた:早く寝させた かたづけをさせた:片付けをさせた てつだいをさせた:手伝いをさせた""")
EXPER = L("""ふじさんにのぼった:富士山に登った ひこうきにのった:飛行機に乗った すかいだいびんぐをした:スカイダイビングをした
かいがいりょこうにいった:海外旅行に行った いぬをかった:犬を飼った ぼらんてぃあをした:ボランティアをした
まらそんにでた:マラソンに出た ゆきをみた:雪を見た おんせんにはいった:温泉に入った きものをきた:着物を着た""")
WISH = L("""いちどいってみたい:一度行ってみたい いつかすんでみたい:いつか住んでみたい もういちどたべたい:もう一度食べたい
ちょうせんしてみたい:挑戦してみたい ならってみたい:習ってみたい""")
CAUSE = L("""でんしゃがおくれた:電車が遅れた ねぼうした:寝坊した みちがこんでいた:道が混んでいた かぜをひいた:風邪をひいた
しごとがながびいた:仕事が長引いた よていがはいった:予定が入った あめがつよかった:雨が強かった
こどもがねつをだした:子どもが熱を出した めざましがならなかった:目覚ましが鳴らなかった じこがあった:事故があった""")
RESULT = L("""ちこくしました:遅刻しました まにあいませんでした:間に合いませんでした さんかできません:参加できません
やすませてください:休ませてください すこしおくれます:少し遅れます きゃんせるします:キャンセルします
ひにちをかえてもらえますか:日にちを変えてもらえますか""")
REGION = L("""ぜんこくてきに:全国的に かんとうちほうでは:関東地方では きゅうしゅうでは:九州では にほんかいがわでは:日本海側では
とうほくでは:東北では きんきでは:近畿では とないでは:都内では さんかんぶでは:山間部では""")
WEATHER = L("""あめのよほうです:雨の予報です ゆきがふるでしょう:雪が降るでしょう はれるでしょう:晴れるでしょう
くもりのちあめです:曇りのち雨です かぜがつよくなるでしょう:風が強くなるでしょう きおんがあがるでしょう:気温が上がるでしょう
ねっちゅうしょうにちゅういしてください:熱中症に注意してください らいうのおそれがあります:雷雨のおそれがあります""")
NEWS = L("""あたらしいほうりつがせいりつしました:新しい法律が成立しました かぶかがじょうしょうしました:株価が上昇しました
しんかんせんがうんてんをみあわせています:新幹線が運転を見合わせています ちいさなじしんがありました:小さな地震がありました
せんきょのけっかがはっぴょうされました:選挙の結果が発表されました ねだんがあがるそうです:値段が上がるそうです""")
NUM = [("いち", "1", "一"), ("に", "2", "二"), ("さん", "3", "三"), ("よ", "4", "四"), ("ご", "5", "五"),
       ("ろく", "6", "六"), ("しち", "7", "七"), ("はち", "8", "八"), ("く", "9", "九"), ("じゅう", "10", "十")]
NIN = [("ひとり", "1人", "一人"), ("ふたり", "2人", "二人"), ("さんにん", "3人", "三人"), ("よにん", "4人", "四人"),
       ("ごにん", "5人", "五人"), ("ろくにん", "6人", "六人")]
SCHOOL_NOTICE = L("""うんどうかい:運動会 さんかんび:参観日 えんそく:遠足 ほごしゃかい:保護者会 にゅうがくしき:入学式
そつぎょうしき:卒業式 ぶんかさい:文化祭 しゅうがくりょこう:修学旅行 こじんめんだん:個人面談 ぴーてぃーえー:PTA""")
SCHOOL_TAIL = L("""のおしらせです:のお知らせです はうてんのばあいえんきになります:は雨天の場合延期になります
にさんかします:に参加します のもちものをかくにんしてください:の持ち物を確認してください のにっていがきまりました:の日程が決まりました""")
TRAIT = L("""やさしい:優しい おもしろい:面白い まじめ:まじめ しんせつ:親切 たよりになる:頼りになる きびしい:厳しい
あかるい:明るい おとなしい:おとなしい""")


SURNAME = L("""やまだ:山田 たなか:田中 さとう:佐藤 すずき:鈴木 たかはし:高橋 いとう:伊藤 わたなべ:渡辺 なかむら:中村
こばやし:小林 かとう:加藤 よしだ:吉田 やまもと:山本 さいとう:斎藤 まつもと:松本 いのうえ:井上 きむら:木村 はやし:林
しみず:清水 やまぐち:山口 もり:森 いけだ:池田 はしもと:橋本 いしかわ:石川 おがわ:小川 まえだ:前田""")
NUMPRE = [("", ""), ("あしたは", "明日は"), ("きょうは", "今日は"), ("こんどは", "今度は"), ("どようびは", "土曜日は"), ("らいしゅうは", "来週は")]


def num_alt(r, s1, s2, rest_r, rest_s, pre=("", "")):
    return (pre[0] + r + rest_r, pre[1] + s1 + rest_s + " || " + pre[1] + s2 + rest_s)


def diary_scene(g):
    a, b = g.rnd.sample(ACT, 2)
    t = g.c(1, 2, 3)
    pre = g.c(J(g.pick(gen10k.PAST), K("は")), K(""), ("あさ", "朝"), ("よる", "夜"))
    if t == 1:
        return J(pre, conj(a, "te"), K(g.c("から", "、")), conj(b, "ta"))
    if t == 2:
        return J(pre, conj(a, "ta"), K("あと"), conj(b, g.c("ta", "te+しまった")))
    return J(pre, conj(a, "nagara"), conj(b, g.c("ta", "mashita")))


def cooking_scene(g):
    t = g.c(1, 2, 3)
    ig = g.pick(INGR)
    if t == 1:
        return J(ig, K("を"), g.pick(CUT), g.pick(COOK))
    if t == 2:
        ig2 = g.pick(INGR)
        if ig2 == ig:
            ig2 = g.pick(INGR)
        return J(ig, K("と"), ig2, K("を"), g.pick(COOK))
    return J(ig, K("は"), g.c(("さっとゆでておきます", "さっとゆでておきます"), ("さきにいためておきます", "先に炒めておきます"),
                              ("みずにさらしておきます", "水にさらしておきます"), ("あとでくわえます", "あとで加えます")))


def direction_scene(g):
    t = g.c(1, 2, 3)
    lm = g.pick(LANDMARK)
    if t == 1:
        return J(g.pick(ORD), K("の"), lm, K("を"), g.c(("みぎにまがって", "右に曲がって"), ("ひだりにまがって", "左に曲がって"), ("わたって", "渡って")),
                 g.c(K("ください"), ("すぐです", "すぐです"), ("まっすぐです", "まっすぐです"), K("")))
    if t == 2:
        return J(lm, K("の"), g.c(("てまえ", "手前"), ("むこうがわ", "向こう側"), ("となり", "隣"), ("まえ", "前")), K("に"),
                 g.c(("あります", "あります"), ("みせがあります", "店があります"), ("たっています", "立っています")))
    pl = g.pick(gen10k.PLACE)
    return J(pl, K("まで"), g.c(("あるいて", "歩いて"), ("くるまで", "車で"), ("じてんしゃで", "自転車で")),
             g.c(("どのくらいかかりますか", "どのくらいかかりますか"), ("いけますか", "行けますか"), ("すぐです", "すぐです")))


def phone_scene(g):
    t = g.c(1, 2, 3)
    if t == 1:
        return g.pick(PHONE)
    bp = g.pick(gen10k.BIZPERSON) if g.p(0.3) else g.pick(SURNAME)
    if g.p(0.25):
        return J(g.c(("えいぎょうぶ", "営業部"), ("そうむぶ", "総務部"), ("じんじぶ", "人事部"), ("けいりぶ", "経理部"), ("かいはつぶ", "開発部"), ("こうほうぶ", "広報部")), K("の"), g.pick(SURNAME),
                 g.c(K("です"), K("と申します") if False else ("ともうします", "と申します"), ("さまはいらっしゃいますか", "様はいらっしゃいますか")))
    if t == 2:
        return J(bp, K("は"), g.c(("ただいまがいしゅつしております", "ただいま外出しております"), ("かいぎちゅうです", "会議中です"),
                                  ("ほんじつおやすみをいただいております", "本日お休みをいただいております"), ("もうすぐもどります", "もうすぐ戻ります")))
    return J(bp, K("に"), g.c(("おつたえしておきます", "お伝えしておきます"), ("かわりましょうか", "代わりましょうか"),
                              ("おでんわがあったとつたえてください", "お電話があったと伝えてください")))


def apology_scene(g):
    t = g.c(1, 2)
    if t == 1:
        pre = g.c(K(""), ("このたびは", "このたびは"), ("ほんとうに", "本当に"), J(g.pick(SURNAME), K("さん、")), J(g.pick(gen10k.BIZPERSON), K("、")))
        if g.p(0.4):
            return J(pre, g.pick(gen10k.DOC + MAIL_TOPIC3), K("の"), g.c(("しゅうせいが", "修正が"), ("ていしゅつが", "提出が"), ("れんらくが", "連絡が")), ("おくれてしまい", "遅れてしまい"), g.pick(APOEND))
        return J(pre, g.pick(APOLOGY), g.pick(APOEND))
    return J(g.pick(THANKS), g.pick(THANKFOR))


def passive_scene(g):
    t = g.c(1, 2)
    if t == 1:
        who = g.pick(gen10k.PERSON + gen10k.BIZPERSON + [("せんせい", "先生")])
        return J(g.c(K(""), J(g.pick(gen10k.PAST), K("は"))), who, K("に"), g.pick(PASSIVE))
    return J(g.c(("むすこに", "息子に"), ("むすめに", "娘に"), ("こどもに", "子どもに")), g.pick(CAUS))


def exper_scene(g):
    t = g.c(1, 2, 3)
    if t == 1:
        return J(g.pick(EXPER), g.c(K("ことがある"), K("ことがない"), K("ことがあります"), K("ことはありますか")))
    if t == 2:
        return J(g.pick(gen10k.CITY), K("には"), g.pick(WISH), K(g.c("", "です", "な")))
    return J(g.c(("ことしこそ", "今年こそ"), ("らいねんは", "来年は"), ("いつか", "いつか")), g.pick(gen10k.HOBBY), K("を"),
             g.c(("はじめたい", "始めたい"), ("ならいたい", "習いたい"), ("やってみたい", "やってみたい")))


def reason_scene(g):
    cs, rs = g.pick(CAUSE), g.pick(RESULT)
    conn = g.c("ので", "ため", "から")
    if conn == "から" and rs[1].endswith("ません"):
        conn = "ので"
    pre = g.c(K(""), K(""), ("すみません、", "すみません、"), ("きょうは", "今日は"), ("けさは", "今朝は"), J(g.pick(gen10k.BIZPERSON), K("、")))
    return J(pre, cs, K(conn), rs)


def weather_scene(g):
    t = g.c(1, 2)
    if t == 1:
        near = [t for t in gen10k.FUTURE if t[1] in ("明日", "明後日", "今夜", "今晩", "週末", "今週末", "午後", "土曜日", "日曜日", "金曜日")]
        return J(g.rnd.choice(near), K("は"), g.pick(REGION), g.pick(WEATHER))
    return g.pick(NEWS)


def count_scene(g):
    t = g.c(1, 2, 3)
    if t == 1:
        n = g.rnd.choice(NUM)
        half = g.p(0.4)
        r = n[0] + "じ" + ("はん" if half else "")
        s1 = n[1] + "時" + ("半" if half else "")
        s2 = n[2] + "時" + ("半" if half else "")
        tail_r, tail_s = g.c(("にえきまえでまちあわせ", "に駅前で待ち合わせ"), ("からかいぎです", "から会議です"), ("にむかえにいきます", "に迎えに行きます"),
                             ("ごろつきます", "ごろ着きます"), ("までにかえります", "までに帰ります"))
        return num_alt(r, s1, s2, tail_r, tail_s, g.rnd.choice(NUMPRE))
    if t == 2:
        n = g.rnd.choice(NIN)
        tail_r, tail_s = g.c(("でよやくしました", "で予約しました"), ("ですがせきはありますか", "ですが席はありますか"), ("でいきます", "で行きます"),
                             ("ぶんのちけっとをかいました", "分のチケットを買いました"))
        return num_alt(n[0], n[1], n[2], tail_r, tail_s, g.rnd.choice(NUMPRE))
    r, s1, s2 = g.c(("いっしゅうかん", "1週間", "一週間"), ("にしゅうかん", "2週間", "二週間"), ("さんしゅうかん", "3週間", "三週間"),
                    ("いっかげつ", "1か月", "一か月"), ("にかげつ", "2か月", "二か月"), ("さんかげつ", "3か月", "三か月"),
                    ("ふつか", "2日", "二日"), ("みっか", "3日", "三日"), ("いつか", "5日", "五日"), ("とおか", "10日", "十日"))
    tail_r, tail_s = g.c(("ほどかかります", "ほどかかります"), ("やすみをとりました", "休みを取りました"), ("まえにとどきました", "前に届きました"))
    return num_alt(r, s1, s2, tail_r, tail_s, g.rnd.choice(NUMPRE[:1] + [("しゅうりに", "修理に"), ("はいそうに", "配送に"), ("てつづきに", "手続きに")]) if tail_r == "ほどかかります" else ("", ""))


def school_scene(g):
    ev = g.pick(SCHOOL_NOTICE)
    if g.p(0.5):
        return J(ev, g.pick(SCHOOL_TAIL))
    return J(g.pick(gen10k.FUTURE), K("の"), ev, K("は"), g.c(("たいいくかんでおこないます", "体育館で行います"), ("ちゅうしになりました", "中止になりました"),
                                                            ("ごぜんちゅうでおわります", "午前中で終わります")))


def people_scene(g):
    who = g.pick(gen10k.PERSON + gen10k.BIZPERSON)
    tr = g.pick(TRAIT)
    adj_i = tr[1].endswith("い") and tr[1] not in ("まじめ",)
    if g.p(0.5):
        return J(who, K("は"), K(g.c("すごく", "とても", "ほんとに")), tr, K(g.c("", "よ", "ね") if adj_i else g.c("だ", "だよ", "です")))
    return J(who, K("の"), g.c(("いいところは", "いいところは"), ("いいところって", "いいところって")), tr, K("" if adj_i else "な"), K(g.c("ところ", "ところです")))


SCENES3 = [(diary_scene, 12), (cooking_scene, 9), (direction_scene, 9), (phone_scene, 8), (apology_scene, 7), (passive_scene, 9),
           (exper_scene, 9), (reason_scene, 9), (weather_scene, 7), (count_scene, 8), (school_scene, 6), (people_scene, 7)]


def gen3(n, hold, seed, avoid):
    g = Gen(seed, hold)
    out, seen = [], set(avoid)
    names = [s for s, _ in SCENES3]
    weights = [w for _, w in SCENES3]
    tries = 0
    while len(out) < n and tries < n * 200:
        tries += 1
        fn = g.rnd.choices(names, weights)[0]
        g.used_hold = False
        r, s = fn(g)
        r, s = r.replace("?", "？"), s.replace("?", "？")
        if hold and not g.used_hold:
            continue
        if r in seen or len(r) < 6:
            continue
        seen.add(r)
        out.append((fn.__name__.replace("_scene", ""), r, s))
    return out


def main():
    dev_path, hold_path = sys.argv[1], sys.argv[2]
    n_dev = int(sys.argv[3]) if len(sys.argv) > 3 else 8000
    n_hold = int(sys.argv[4]) if len(sys.argv) > 4 else 2000
    seed = int(sys.argv[5]) if len(sys.argv) > 5 else 20261210
    avoid = set()
    if len(sys.argv) > 6:
        for p in sys.argv[6].split(","):
            for line in open(p, encoding="utf-8"):
                if line.strip() and not line.startswith("#"):
                    avoid.add(line.split("\t")[0])
    dev = gen3(n_dev, False, seed, avoid)
    avoid |= {r for _, r, _ in dev}
    hold = gen3(n_hold, True, seed + 1, avoid)
    with open(dev_path, "w", encoding="utf-8", newline="\n") as f:
        cur = None
        for cat, r, s in sorted(dev, key=lambda x: x[0]):
            if cat != cur:
                f.write(f"#= r3_{cat}\n"); cur = cat
            f.write(f"{r}\t{s}\n")
    with open(hold_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("#= holdout5\n")
        for cat, r, s in hold:
            f.write(f"{r}\t{s}\n")
    print(len(dev), len(hold))


if __name__ == "__main__":
    main()
