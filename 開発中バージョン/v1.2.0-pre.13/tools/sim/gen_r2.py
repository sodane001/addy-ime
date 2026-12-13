"""Round-2 sentence generator: NEW sentence patterns (not used while tuning round 1) for a fresh 10,000-sentence run.
usage: python -I gen_r2.py <out_dev.tsv> <out_hold.tsv> [n_dev=8000] [n_hold=2000] [seed=20261209]

Re-uses the typed lexicon / conjugation of gen10k.py and adds new vocabulary + new scenes:
person-verbs, adjectives (i/na), requests & questions, health, family/home, shopping, opinions,
conditionals, formal mail phrases, SNS-ish chat. Same 4:1 holdout partition (idx%5==4).
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen10k import *  # noqa: F401,F403  (lexicon, V, conj, Gen, J, K, L)
import gen10k

# ---------------------------------------------------------------- new lexicon
SYMPTOM = L("""ねつがある:熱がある せきがでる:咳が出る はなみずがとまらない:鼻水が止まらない ずつうがする:頭痛がする
さむけがする:寒気がする めまいがする:めまいがする はきけがする:吐き気がする からだがだるい:体がだるい
のどがいたい:喉が痛い くしゃみがとまらない:くしゃみが止まらない""")
CHORE = L("""ごみをだす:ごみを出す せんたくをする:洗濯をする かいものにいく:買い物に行く ごはんをつくる:ご飯を作る
いぬのさんぽをする:犬の散歩をする ふろをわかす:風呂を沸かす おさらをあらう:お皿を洗う ふとんをほす:布団を干す
へやをかたづける:部屋を片付ける しょるいをせいりする:書類を整理する""")
KIDACT = L("""ほいくえんにむかえにいく:保育園に迎えに行く がっこうにおくっていく:学校に送っていく しゅくだいをみてあげる:宿題を見てあげる
こうえんであそばせる:公園で遊ばせる おふろにいれる:お風呂に入れる ねかしつける:寝かしつける""")
GOODS = L("""せんざい:洗剤 といれっとぺーぱー:トイレットペーパー てぃっしゅ:ティッシュ しゃんぷー:シャンプー はぶらし:歯ブラシ
でんち:電池 ごみぶくろ:ごみ袋 こめ:米 たまご:卵 ぎゅうにゅう:牛乳 ぱん:パン ちょうみりょう:調味料 くすり:薬 ばんそうこう:絆創膏
めがね:眼鏡 かさ:傘 くつした:靴下 ふくろ:袋 じゅうでんき:充電器 けーぶる:ケーブル""")
OPINION_N = L("""このあん:この案 あのみせ:あの店 いまのやりかた:今のやり方 あたらしいしすてむ:新しいシステム このほん:この本
こんかいのけいかく:今回の計画 さっきのせつめい:さっきの説明 そのあいであ:そのアイデア このえいが:この映画 あのどらま:あのドラマ""")
COLOR = L("あか:赤 あお:青 しろ:白 くろ:黒 きいろ:黄色 みどり:緑 ちゃいろ:茶色 はいいろ:灰色 むらさき:紫 ぴんく:ピンク")
SIZE = L("ひとつうえのさいず:一つ上のサイズ ちがういろ:違う色 おおきいさいず:大きいサイズ ちいさいさいず:小さいサイズ べつのいろ:別の色")
MAIL_TOPIC = L("""さきほどのごいらい:先ほどのご依頼 らいしゅうのうちあわせ:来週の打ち合わせ みつもり:見積もり
けいやくこうしん:契約更新 のうきへんこう:納期変更 せいきゅうしょ:請求書 しすてむしょうがい:システム障害
にってい:日程 たいおうほうしん:対応方針 さいようめんせつ:採用面接 きかくのしんちょく:企画の進捗""")
TOOL = L("""ぺん:ペン はさみ:はさみ かさ:傘 じゅうでんき:充電器 のーと:ノート じしょ:辞書 けしごむ:消しゴム ほっちきす:ホッチキス
でんたく:電卓 まんが:漫画 ほん:本 ちょうりき:調理器 くるま:車 じてんしゃ:自転車 かめら:カメラ ぱそこん:パソコン""")
WHERE_Q = L("""といれ:トイレ えき:駅 えれべーたー:エレベーター かいぎしつ:会議室 れじ:レジ うけつけ:受付 でぐち:出口
いりぐち:入口 ばすてい:バス停 ちゅうしゃじょう:駐車場 こいんろっかー:コインロッカー じどうはんばいき:自動販売機""")
FEELV = L("""うれしい:嬉しい かなしい:悲しい さびしい:寂しい くやしい:悔しい はずかしい:恥ずかしい なつかしい:懐かしい
こわい:怖い ねむい:眠い だるい:だるい ひまだ:暇だ""")
SNS = L("""いいね:いいね ふぉろー:フォロー とうこう:投稿 すとーりー:ストーリー りぽすと:リポスト はいしん:配信 こめんと:コメント
らいぶ:ライブ どうが:動画 しゃしん:写真""")
SPORT = L("""さっかー:サッカー やきゅう:野球 てにす:テニス ばすけ:バスケ ばれー:バレー すいえい:水泳 まらそん:マラソン
たっきゅう:卓球 らぐびー:ラグビー ばどみんとん:バドミントン""")
JOBACT = L("""ざんぎょうする:残業する しゅっきんする:出勤する ていじであがる:定時で上がる ゆうきゅうをとる:有給を取る
てれわーくする:テレワークする しゅっちょうする:出張する ちょっきする:直帰する はやびけする:早引けする""")


def pv_scene(g):
    """person + verb (PERSONV was unused in round 1)"""
    ps = g.pick(PERSON)
    v = g.rnd.choice(PERSONV)
    parts = {"あう": "に", "れんらく": "に", "そうだん": "に", "でんわ": "に", "めーる": "に",
             "ききにいく": "に", "おしえる": "に", "てがみをかく": "に"}
    kind = g.c("past", "fut", "none", "hisa")
    if kind == "past":
        pre = J(g.pick([t for t in gen10k.PAST if t not in gen10k.FUTURE]), K("は"))
        f = g.c("ta", "mashita")
    elif kind == "fut":
        pre = g.c(J(g.pick([t for t in gen10k.FUTURE if t not in gen10k.PAST]), K("は")), K("あとで"), ("いまから", "今から"))
        f = g.c("you", "tai", "te+みる", "te+おく", "nakya", "masu", "te+みます")
    else:
        pre = K("") if kind == "none" else ("ひさしぶりに", "久しぶりに")
        f = g.c("ta", "mashita", "you", "tai", "te+みる", "nakya", "masu")
    if v[0] in ("おしえる",):
        return J(pre, ps, K("に"), g.pick(SUBJECT), K("を"), conj(v, f))
    return J(pre, ps, K(parts[v[0]]), conj(v, f))


def adj_scene(g):
    t = g.c(1, 2, 3, 4, 5)
    if t == 1:
        th, aj = g.pick(THING), g.pick(THING_ADJ)
        return J(g.c(K("この"), K("その"), K("あの")), th, K(g.c("は", "、", "って")), g.c(aj, J((aj[0][:-1], aj[1][:-1]), K(g.c("すぎる", "かった", "くない") if aj[1] == "かわいい" else g.c("すぎる", "かった", "くない", "そう")))), K(g.c("", "ね", "よ", "な")))
    if t == 2:
        pl, aj = g.pick(PLACE + SPOT), g.pick(PLACE_ADJ)
        frm = g.c(J(("えきから", "駅から")), J(("いえから", "家から")), K("")) if aj[1] in ("遠い", "近い") else K("")
        return J(pl, K("は"), frm, g.c(aj, J((aj[0][:-1], aj[1][:-1]), K("かった"))), K(g.c("", "です", "ね")))
    if t == 3:
        th, na = g.pick(THING + PLACE), g.pick(NA_ADJ)
        return J(th, K("は"), na, K(g.c("だ", "です", "だった", "でした", "じゃない", "そう", "になった")))
    if t == 4:
        na, th = g.pick(NA_ADJ), g.pick(THING + PLACE)
        return J(na, K("な"), th, g.c(K("がほしい"), K("だね"), ("をさがしている", "を探している"), K("がいい")))
    fv = g.pick(FEELV)
    return J(g.c(K(""), K("なんか"), K("ちょっと"), K("すごく"), ("ほんとうに", "本当に")), fv, K(g.c("", "な", "です", "なあ")))


def request_scene(g):
    t = g.c(1, 2, 3, 4, 5)
    if t == 1:
        tl = g.pick(TOOL)
        return J(tl, K("を"), g.c(("かしてくれる", "貸してくれる"), ("かしてもらえますか", "貸してもらえますか"), ("かしてください", "貸してください"),
                                   ("かえしてね", "返してね"), ("とってくれる", "取ってくれる")), K(g.c("？", "")))
    if t == 2:
        w = g.pick(WHERE_Q)
        return J(w, K(g.c("は", "って")), g.c(K("どこですか"), K("どこにありますか"), K("どこ"), K("どっち")), K("？"))
    if t == 3:
        tm = g.pick(gen10k.FUTURE)
        return J(tm, K(g.c("は", "って")), g.c(("なんじにあつまる", "何時に集まる"), ("なんじからですか", "何時からですか"), ("どこにいけばいい", "どこに行けばいい"),
                                              ("なにをもっていけばいい", "何を持っていけばいい"), ("だれがくるの", "誰が来るの")), K("？"))
    if t == 4:
        dc = g.pick(DOC)
        return J(K(g.c("すみません、", "すみません", "")), dc, K("を"), g.c(("みせていただけますか", "見せていただけますか"), ("もういちどおくってもらえますか", "もう一度送ってもらえますか"),
                                                                       ("どこにほぞんしましたか", "どこに保存しましたか"), ("さがしています", "探しています")))
    ps = g.pick(PERSON)
    return J(ps, K("に"), g.c(("よろしくつたえてください", "よろしく伝えてください"), ("でんわするようにいって", "電話するように言って"),
                               ("れんらくしておいて", "連絡しておいて"), ("きいてみて", "聞いてみて")), K(g.c("", "ね", "ください")))


def health_scene(g):
    t = g.c(1, 2, 3, 4)
    sy = g.pick(SYMPTOM)
    if t == 1:
        pre = g.c(K(""), ("けさから", "今朝から"), ("きのうから", "昨日から"), K("ずっと"))
        if g.p(0.3):
            return J(pre, sy)
        return J(pre, sy, K(g.c("ので", "から")),
                 g.c(("きょうはやすみます", "今日は休みます"), ("びょういんにいきます", "病院に行きます"), ("はやくねます", "早く寝ます")))
    if t == 2:
        return J(sy, K("ときは"), g.c(("くすりをのんでください", "薬を飲んでください"), ("むりしないでね", "無理しないでね"), ("すぐにれんらくしてください", "すぐに連絡してください")))
    if t == 3:
        bd = g.pick(BODY)
        return J(bd, K("が"), g.c(("いたくて", "痛くて"), ("かゆくて", "かゆくて"), ("はれて", "腫れて")), g.c(("ねむれなかった", "眠れなかった"), ("あるけない", "歩けない"), ("しゅうちゅうできない", "集中できない")))
    return J(g.c(("けんこうしんだん", "健康診断"), ("はいしゃ", "歯医者"), ("びょういん", "病院"), ("さいけんさ", "再検査")), K("の"),
             g.c(("よやくをした", "予約をした"), ("けっかがでた", "結果が出た"), ("ひがきまった", "日が決まった"), ("よやくをわすれていた", "予約を忘れていた")))


def home_scene(g):
    t = g.c(1, 2, 3)
    if t == 1:
        ch = g.pick(CHORE)
        r, s = ch
        tail = g.c(("のをわすれた", "のを忘れた"), ("のがめんどう", "のが面倒"), ("のをてつだって", "のを手伝って"), K("つもり"))
        tm = g.c(K(""), J(g.pick(gen10k.FUTURE + gen10k.PAST), K("は")), ("あさいちで", "朝イチで"), ("かえったら", "帰ったら"))
        return J(tm, ch, tail)
    if t == 2:
        ka = g.pick(KIDACT)
        return J(g.c(("きょうは", "今日は"), ("あしたは", "明日は"), K("")), g.pick([("おっと", "夫"), ("つま", "妻"), ("わたし", "私"), ("ちち", "父"), ("はは", "母")]),
                 K(g.c("が", "が")), ka, g.c(K(""), K("ことになった"), ("よていです", "予定です")))
    gd = g.pick(GOODS)
    if g.p(0.25):
        return J(gd, K("を"), ("かいわすれた", "買い忘れた"))
    st = g.c(("きれそう", "切れそう"), ("なくなった", "なくなった"), ("やすくなってた", "安くなってた"))
    if g.p(0.3):
        return J(gd, K("が"), st)
    conn = g.c("だから", "なので") if st[1] == "切れそう" else g.c("から", "ので")
    return J(gd, K("が"), st, K(conn), g.c(("かってきて", "買ってきて"), ("かっておいた", "買っておいた"), ("あとでかう", "あとで買う")))


def shop_scene(g):
    t = g.c(1, 2, 3)
    th = g.pick(THING)
    if t == 1:
        return J(th, K("の"), g.pick(COLOR), K(g.c("はありますか", "がほしい", "にした", "もいいね")))
    if t == 2:
        return J(th, K("を"), g.c(("へんぴんしたい", "返品したい"), ("こうかんしてもらった", "交換してもらった"), ("とりおきしてもらった", "取り置きしてもらった"),
                                   ("ねっとでちゅうもんした", "ネットで注文した"), ("せーるでかった", "セールで買った")))
    return J(g.pick(SIZE), K(g.c("はありますか", "にかえてください", "もありますか", "がちょうどいい")))


def opinion_scene(g):
    t = g.c(1, 2, 3)
    op = g.pick(OPINION_N)
    if t == 1:
        if g.p(0.5):
            return J(op, K("は"), g.pick(NA_ADJ), g.c(("だとおもう", "だと思う"), ("だとおもいます", "だと思います"), ("じゃないかな", "じゃないかな")))
        return J(op, K("は"), g.pick(MEDIA_ADJ), g.c(("とおもう", "と思う"), ("とおもいます", "と思います"), ("んじゃないかな", "んじゃないかな")))
    if t == 2:
        a, b = g.pick(gen10k.CITY), g.pick(gen10k.CITY)
        if a == b:
            b = g.pick(gen10k.CITY)
        return J(a, K("より"), b, K("のほうが"), g.c(g.pick(PLACE_ADJ), J(g.pick(NA_ADJ), K("だ"))), g.c(K(""), K("よ"), ("とおもう", "と思う")))
    return J(op, K("に"), g.c(("さんせいです", "賛成です"), ("はんたいです", "反対です"), ("ぎもんがあります", "疑問があります"), ("きょうみがある", "興味がある")))


def cond_scene(g):
    t = g.c(1, 2, 3)
    if t == 1:
        w = g.c(("あめがふったら", "雨が降ったら"), ("じかんがあれば", "時間があれば"), ("はれたら", "晴れたら"), ("まにあわなかったら", "間に合わなかったら"),
                ("おわったら", "終わったら"), ("ついたら", "着いたら"))
        return J(w, g.c(J(g.pick(PLACE), K("に"), conj(GO, g.c("you", "tai", "masu", "dict"))), J(("れんらくして", "連絡して")), J(("ちゅうしにします", "中止にします")),
                       J(("おしえてください", "教えてください"))))
    if t == 2:
        pl = g.pick(gen10k.PLACE)
        return J(pl, K("に"), conj(GO, "dict"), K("なら"),g.c(("えきからばすがべんりです", "駅からバスが便利です"), ("はやめにでたほうがいい", "早めに出たほうがいい"), ("いっしょにいこう", "一緒に行こう")))
    ja = g.pick(JOBACT)
    return J(g.pick(gen10k.FUTURE), K("は"), ja, g.c(K("かもしれない"), ("よていです", "予定です"), K("つもりです"), K("ことになりました")))


def mail_scene(g):
    t = g.c(1, 2, 3, 4)
    mt = g.pick(MAIL_TOPIC)
    if t == 1:
        return J(mt, K(g.c("について", "につきまして", "の")), g.c(("ごれんらくいたしました", "ご連絡いたしました"), ("ごそうだんがあります", "ご相談があります"),
                                                          ("かくにんさせていただきたいです", "確認させていただきたいです")))
    if t == 2:
        return J(mt, K("の"), g.c(("けん", "件"), ("ないよう", "内容")), K("、"), g.c(("しょうちいたしました", "承知いたしました"), ("ありがとうございます", "ありがとうございます"),
                                                                                 ("かくにんいたしました", "確認いたしました")))
    if t == 3:
        return J(g.c(("いつもおせわになっております", "いつもお世話になっております"), ("おつかれさまです", "お疲れさまです")), K("。"),
                 mt, K("について"), g.c(("ごほうこくします", "ご報告します"), ("しつもんがあります", "質問があります"), ("おしらせします", "お知らせします")))
    return J(g.c(("ごへんしんおまちしております", "ご返信お待ちしております"), ("なにとぞよろしくおねがいいたします", "何卒よろしくお願いいたします"),
                 ("ごけんとうのほどよろしくおねがいします", "ご検討のほどよろしくお願いします"), ("ひきつづきよろしくおねがいします", "引き続きよろしくお願いします")))


def sns_scene(g):
    t = g.c(1, 2, 3)
    if t == 1:
        sn = g.pick(SNS)
        if sn[1] in ("いいね", "フォロー", "リポスト"):
            vb = g.c(K("した"), K("しました"), ("けした", "消した"))
        else:
            vb = g.c(("みた", "見た"), ("のせた", "載せた"), ("けした", "消した"), ("あげた", "上げた"))
        return J(g.c(K("さっき"), J(("きのう", "昨日")), K("")), sn, K("を"), vb, K(g.c("", "よ", "！")))
    if t == 2:
        sp = g.pick(SPORT)
        if g.p(0.5):
            pre, res = ("きのうの", "昨日の"), g.c(("かった", "勝った"), ("まけた", "負けた"), ("ちゅうしになった", "中止になった"))
        else:
            pre, res = g.c(("こんどの", "今度の"), ("らいしゅうの", "来週の")), g.c(("みにいく", "見に行く"), ("たのしみ", "楽しみ"), ("ちゅうしになった", "中止になった"))
        return J(pre, sp, K("の"), g.c(("しあい", "試合"), ("たいかい", "大会")), K(g.c("は", "、")), res)
    return J(g.c(K("まじで"), K("ほんとに"), K("めっちゃ")), g.pick(FEELV + gen10k.MEDIA_ADJ), K(g.c("", "んだけど", "わ")))


SCENES2 = [(pv_scene, 12), (adj_scene, 12), (request_scene, 12), (health_scene, 9), (home_scene, 10), (shop_scene, 8),
           (opinion_scene, 9), (cond_scene, 9), (mail_scene, 9), (sns_scene, 8)]


def gen2(n, hold, seed, avoid):
    g = Gen(seed, hold)
    out, seen = [], set(avoid)
    names = [s for s, _ in SCENES2]
    weights = [w for _, w in SCENES2]
    tries = 0
    while len(out) < n and tries < n * 80:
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
    seed = int(sys.argv[5]) if len(sys.argv) > 5 else 20261209
    avoid = set()
    if len(sys.argv) > 6:
        for p in sys.argv[6].split(","):
            for line in open(p, encoding="utf-8"):
                if line.strip() and not line.startswith("#"):
                    avoid.add(line.split("\t")[0])
    dev = gen2(n_dev, False, seed, avoid)
    avoid |= {r for _, r, _ in dev}
    hold = gen2(n_hold, True, seed + 1, avoid)
    with open(dev_path, "w", encoding="utf-8", newline="\n") as f:
        cur = None
        for cat, r, s in sorted(dev, key=lambda x: x[0]):
            if cat != cur:
                f.write(f"#= r2_{cat}\n"); cur = cat
            f.write(f"{r}\t{s}\n")
    with open(hold_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("#= holdout4\n")
        for cat, r, s in hold:
            f.write(f"{r}\t{s}\n")
    print(len(dev), len(hold))


if __name__ == "__main__":
    main()
