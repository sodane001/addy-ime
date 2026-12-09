"""Dictionary top-candidate audit word list (MS-IME off weakness: 本車/参加車/心肺/雲って).
usage: python -I audit_words.py <out_words.txt> <out_expected.tsv>
Words = DEV partition of the gen10k lexicon (holdout-partition words are NEVER audited) + an independent list of
common everyday words. Each word is audited bare and with を (a typical clause).
"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen10k as G

COMMON = G.L("""しんぱい:心配 ようじ:用事 せんぽう:先方 しょうがい:障害 ほんしゃ:本社 さんかしゃ:参加者 くもり:曇り はれ:晴れ
かぜ:風 けしき:景色 よてい:予定 れんらく:連絡 しごと:仕事 ざんぎょう:残業 きゅうりょう:給料 りょうきん:料金 ねだん:値段
てんき:天気 きおん:気温 たいちょう:体調 ねつ:熱 せき:咳 くすり:薬 けが:けが ちこく:遅刻 けっせき:欠席 しゅっせき:出席
そうたい:早退 やすみ:休み しゅくはく:宿泊 じこ:事故 じしん:地震 ていでん:停電 だんすい:断水 こうじ:工事 じゅうたい:渋滞
えんちょう:延長 ちゅうし:中止 えんき:延期 へんきん:返金 しはらい:支払い ふりこみ:振込 けっさい:決済 ざんだか:残高
ちょきん:貯金 かけい:家計 ぜいきん:税金 ほけん:保険 ねんきん:年金 じゅうしょ:住所 でんわばんごう:電話番号 なまえ:名前
しゅみ:趣味 とくい:得意 にがて:苦手 せいかく:性格 きぶん:気分 きもち:気持ち げんき:元気 えがお:笑顔 なみだ:涙
ゆめ:夢 もくひょう:目標 けいかく:計画 じゅんばん:順番 ばしょ:場所 じかん:時間 きかん:期間 きげん:期限 しめきり:締切
ないよう:内容 もんだい:問題 かいけつ:解決 げんいん:原因 けっか:結果 りゆう:理由 ほうほう:方法 せつめい:説明 しつもん:質問
こたえ:答え いけん:意見 かんそう:感想 ほうこく:報告 そうだん:相談 けいやく:契約 ちゅうもん:注文 はっそう:発送 とうちゃく:到着
はいたつ:配達 にゅうか:入荷 ざいこ:在庫 しなぎれ:品切れ ていきゅうび:定休日 えいぎょうじかん:営業時間 よやくせい:予約制
まどぐち:窓口 うけつけ:受付 しんさつ:診察 けんさ:検査 にゅういん:入院 たいいん:退院 しゅじゅつ:手術 よぼうせっしゅ:予防接種
かんせん:感染 しょうじょう:症状 ずつう:頭痛 ふくつう:腹痛 はきけ:吐き気 めまい:めまい ねぶそく:寝不足 つかれ:疲れ
うんどう:運動 さんぽ:散歩 きんとれ:筋トレ だいえっと:ダイエット たいじゅう:体重 しょくじ:食事 すいみん:睡眠 しゅうかん:習慣
せんたく:洗濯 そうじ:掃除 りょうり:料理 かいもの:買い物 ごみだし:ごみ出し ひっこし:引っ越し やちん:家賃 おおや:大家
きんじょ:近所 となり:隣 えきまえ:駅前 かいさつ:改札 ほーむ:ホーム のりかえ:乗り換え しゅうでん:終電 しはつ:始発
ていきけん:定期券 うんちん:運賃 ちえん:遅延 うんきゅう:運休 まんいん:満員 ざせき:座席 していせき:指定席 じゆうせき:自由席
たんじょうび:誕生日 けっこんしき:結婚式 そうしき:葬式 おいわい:お祝い おれい:お礼 おわび:お詫び あいさつ:あいさつ
しょうかい:紹介 じこしょうかい:自己紹介 めいし:名刺 しりあい:知り合い かんけい:関係 なかま:仲間 あいて:相手 きょうみ:興味
かんしん:関心 しゅざい:取材 きじ:記事 ほうそう:放送 ばんぐみ:番組 はいゆう:俳優 かしゅ:歌手 きょく:曲 かし:歌詞
しあい:試合 せんしゅ:選手 ゆうしょう:優勝 おうえん:応援 かんせん:観戦 けっしょう:決勝 にんき:人気 ひょうばん:評判
せいせき:成績 じゅけん:受験 ごうかく:合格 ふごうかく:不合格 にゅうがく:入学 そつぎょう:卒業 しゅうしょく:就職 てんしょく:転職
めんせつ:面接 しかく:資格 けんしゅう:研修 しゅっちょう:出張 てんきん:転勤 しょうしん:昇進 きゅうか:休暇 ゆうきゅう:有給
""")

NOUN_LISTS = [G.FOOD, G.DRINK, G.PLACE, G.SHOP, G.CITY, G.PERSON, G.BIZPERSON, G.TIME, G.DOC, G.BIZEVENT, G.ROOM, G.TOPIC,
              G.MEDIA_WATCH, G.MEDIA_READ, G.CARRY, G.THING, G.BODY, G.SUBJECT, G.SCHOOLEV, G.TRANSPORT, G.SPOT, G.HOBBY,
              G.EATERY, G.MEAL, G.DEADLINE, G.FEEL] + list(G.ITN.values())


def main():
    out_words, out_exp = sys.argv[1], sys.argv[2]
    items = {}
    for lst in NOUN_LISTS:
        for i, (r, s) in enumerate(lst):
            if len(lst) >= 5 and i % 5 == 4:
                continue  # holdout partition: never audited
            items.setdefault(r, s)
    for r, s in COMMON:
        items.setdefault(r, s)
    with open(out_words, "w", encoding="utf-8", newline="\n") as fw, open(out_exp, "w", encoding="utf-8", newline="\n") as fe:
        for r, s in items.items():
            if len(r) < 2:
                continue
            for suf in ("", "を"):
                fw.write(r + suf + "\n")
                fe.write(f"{r + suf}\t{s + suf}\n")
    print(len(items))


if __name__ == "__main__":
    main()
