"""Makes the inputs of input.py out of the evaluation sentences: numbers typed with the digit keys, English words typed with the
Shift key, capitals typed by mistake. All three keep the expected text of the sentence."""
import itertools, re

D = {"一": 1, "二": 2, "三": 3, "四": 4, "五": 5, "六": 6, "七": 7, "八": 8, "九": 9}
R1 = {1: ["いち", "いっ"], 2: ["に"], 3: ["さん"], 4: ["よん", "よ", "し"], 5: ["ご"], 6: ["ろく", "ろっ"], 7: ["なな", "しち"], 8: ["はち", "はっ"], 9: ["きゅう", "く"]}
CNT = {"時間": ["じかん"], "時半": ["じはん"], "時": ["じ"], "分間": ["ふんかん", "ぷんかん"], "分": ["ふん", "ぷん"], "日間": ["にちかん"], "日": ["にち"], "月": ["がつ"], "年間": ["ねんかん"], "年": ["ねん"], "人": ["にん"], "回": ["かい"],
       "階": ["かい", "がい"], "本": ["ほん", "ぽん", "ぼん"], "枚": ["まい"], "個": ["こ"], "円": ["えん"], "度": ["ど"], "歳": ["さい"], "台": ["だい"], "冊": ["さつ"], "杯": ["はい", "ぱい", "ばい"], "匹": ["ひき", "ぴき", "びき"], "週間": ["しゅうかん"],
       "週": ["しゅう"], "か月": ["かげつ"], "ヶ月": ["かげつ"], "番": ["ばん"], "割": ["わり"], "件": ["けん"], "名": ["めい"], "泊": ["はく", "ぱく"], "秒": ["びょう"], "倍": ["ばい"], "点": ["てん"], "位": ["い"], "号": ["ごう"], "話": ["わ"], "章": ["しょう"],
       "箱": ["はこ", "ぱこ"], "袋": ["ふくろ", "ぶくろ"], "組": ["くみ"], "足": ["そく"], "着": ["ちゃく"], "代": ["だい"], "ページ": ["ぺーじ"], "キロ": ["きろ"], "メートル": ["めーとる"], "センチ": ["せんち"], "グラム": ["ぐらむ"], "パーセント": ["ぱーせんと"], "リットル": ["りっとる"],
       "駅": ["えき"], "社": ["しゃ"], "軒": ["けん", "げん"], "頭": ["とう"], "羽": ["わ"], "種類": ["しゅるい"], "か所": ["かしょ"], "ヶ所": ["かしょ"], "世紀": ["せいき"], "条": ["じょう"], "曲": ["きょく"], "部": ["ぶ"], "食": ["しょく"], "錠": ["じょう"], "列": ["れつ"], "段": ["だん"], "皿": ["さら"], "勝": ["しょう"], "敗": ["はい", "ぱい"], "対": ["たい"], "号車": ["ごうしゃ"], "号室": ["ごうしつ"], "名様": ["めいさま"], "人分": ["にんぶん"], "人前": ["にんまえ"], "口": ["くち"], "票": ["ひょう"], "畳": ["じょう"], "坪": ["つぼ"], "合": ["ごう"], "字": ["じ"], "行": ["ぎょう"], "問": ["もん"], "巻": ["かん"], "丁目": ["ちょうめ"], "年生": ["ねんせい"], "年度": ["ねんど"], "級": ["きゅう"], "期": ["き"], "周": ["しゅう"], "周年": ["しゅうねん"], "万円": ["まんえん"], "万": ["まん"], "億": ["おく"], "千円": ["せんえん"], "百円": ["ひゃくえん"]}
IDIOM = ("一番", "一度", "一杯", "一部", "一人", "二人", "一日中", "一週", "一階級", "一字", "一行", "一台", "一口", "一合", "一代", "一種", "一社", "一位") # often no number, or read in another way
def value(t):
    n = 0; sec = 0; cur = 0
    for c in t:
        if c in D: cur = D[c]
        elif c == "十": sec += (cur or 1) * 10; cur = 0
        elif c == "百": sec += (cur or 1) * 100; cur = 0
        elif c == "千": sec += (cur or 1) * 1000; cur = 0
        else: return None
    return sec + cur
def readings(t):
    """all ways to read a kanji numeral below 10,000"""
    P = []
    i = 0
    while i < len(t):
        c = t[i]; d = D.get(c)
        nx = t[i + 1] if i + 1 < len(t) else ""
        if d and nx in "百千" and nx:
            b = {"百": {1: ["ひゃく"], 3: ["さんびゃく"], 6: ["ろっぴゃく"], 8: ["はっぴゃく"]}, "千": {1: ["せん", "いっせん"], 3: ["さんぜん"], 8: ["はっせん"]}}[nx]
            P.append(b.get(d) or [r + ("ひゃく" if nx == "百" else "せん") for r in R1[d]]); i += 2
        elif d and nx == "十": P.append([r + x for r in R1[d] for x in ("じゅう", "じゅっ", "じっ")]); i += 2
        elif d: P.append(R1[d]); i += 1
        elif c == "十": P.append(["じゅう", "じゅっ", "じっ"]); i += 1
        elif c == "百": P.append(["ひゃく", "ひゃっ"]); i += 1
        elif c == "千": P.append(["せん"]); i += 1
        else: return []
    return ["".join(x) for x in itertools.product(*P)]
NUM = re.compile(r"[一二三四五六七八九十百千]+")
CN = sorted(CNT, key=len, reverse=True)
def digits(text, reading):
    """the expected text and the reading with the numbers in digits; None if it is not clear what belongs together"""
    out, rd, pos, used = [], "", 0, 0; last = 0; r = reading
    for m in NUM.finditer(text):
        n = m.group(); rest = text[m.end():]
        c = next((c for c in CN if rest.startswith(c)), None)
        if c is None or any((n + c).startswith(w) for w in IDIOM) or (m.start() and text[m.start() - 1] in "第数何約満全"): return None
        v = value(n)
        if v is None or (c in ("日",) and v < 11 and v != 1 and False): return None
        cand = set()
        for x in readings(n):
            for y in CNT[c]:
                k = r.find(x + y, pos)
                while k >= 0: cand.add((k, len(x), len(y))); k = r.find(x + y, k + 1)
        cand = {k for k in cand if m.start() == 0 and k[0] == 0 or m.start() and k[0] and (not "ぁ" <= text[m.start() - 1] <= "ん" or r[k[0] - 1] == text[m.start() - 1])}
        starts = {k[0] for k in cand}
        if len(starts) != 1: return None
        k = max(cand, key=lambda x: x[1])
        rd += r[pos:k[0]] + str(v); pos = k[0] + k[1]
        out.append(text[last:m.start()] + str(v)); last = m.end(); used += 1
    if not used: return None
    return "".join(out) + text[last:], rd + r[pos:]

EN = """エクセル Excel|ワード Word|ズーム Zoom|ライン LINE|グーグル Google|ユーチューブ YouTube|インスタグラム Instagram|ツイッター Twitter|アマゾン Amazon|スラック Slack|チームズ Teams|ウィンドウズ Windows
マック Mac|アイフォン iPhone|アイパッド iPad|アンドロイド Android|ネットフリックス Netflix|アプリ App|データ Data|ファイル File|サーバー Server|システム System|プロジェクト Project|チーム Team|ゲーム Game|カメラ Camera|テスト Test
コード Code|バグ Bug|ブログ Blog|ニュース News|イベント Event|デザイン Design|レビュー Review|リスト List|リンク Link|パスワード Password|アカウント Account|ダウンロード Download|アップデート Update|インストール Install|バックアップ Backup
スケジュール Schedule|ミーティング Meeting|レポート Report|フォルダ Folder|テレビ TV|パソコン PC|ホテル Hotel|カフェ Cafe|パーティー Party|ライブ Live|チケット Ticket|ドラマ Drama|ビデオ Video|サイト Site|ページ Page|ボタン Button
プリンター Printer|マウス Mouse|キーボード Keyboard|モニター Monitor|ルーター Router|メール Mail|スーパー Super|コンビニ Conbini|バス Bus|ピアノ Piano|ギター Guitar|コーヒー Coffee|ワイン Wine|ビール Beer|サッカー Soccer|テニス Tennis""".replace("\n", "|").split("|")
EN = dict(x.split() for x in EN); EN.pop("コンビニ")
ABC = {"PTA": "ぴーてぃーえー", "AI": "えーあい", "SNS": "えすえぬえす", "PDF": "ぴーでぃーえふ", "URL": "ゆーあーるえる", "USB": "ゆーえすびー", "DM": "でぃーえむ", "VPN": "ぶいぴーえぬ", "API": "えーぴーあい", "OS": "おーえす", "CPU": "しーぴーゆー", "UI": "ゆーあい", "IC": "あいしー", "QR": "きゅーあーる", "SSD": "えすえすでぃー"}
hira = lambda t: "".join(chr(ord(c) - 0x60) if "ァ" <= c <= "ヶ" else c for c in t)
K = {}
for row, cs in {"": "あいうえお", "k": "かきくけこ", "g": "がぎぐげご", "z": "ざ じずぜぞ".replace(" ", ""), "d": "だ  でど", "n": "なにぬねの", "h": "はひ へほ", "b": "ばびぶべぼ", "p": "ぱぴぷぺぽ", "m": "まみむめも", "r": "らりるれろ"}.items():
    for c, v in zip(cs, "aiueo"):
        if c != " ": K[c] = row + v
K.update({"さ": "sa", "し": "shi", "す": "su", "せ": "se", "そ": "so", "た": "ta", "ち": "chi", "つ": "tsu", "て": "te", "と": "to", "ふ": "fu", "じ": "ji", "ぢ": "di", "づ": "du", "や": "ya", "ゆ": "yu", "よ": "yo", "わ": "wa", "を": "wo", "ー": "-", "、": ",", "。": ".", "？": "?", "！": "!", "ゔ": "vu"})
Y = {"き": "ky", "ぎ": "gy", "し": "sh", "じ": "j", "ち": "ch", "に": "ny", "ひ": "hy", "び": "by", "ぴ": "py", "み": "my", "り": "ry"}
for a, b in Y.items():
    for c, v in zip("ゃゅょ", "auo"): K[a + c] = b + v
K.update({"しぇ": "she", "じぇ": "je", "ちぇ": "che", "ふぁ": "fa", "ふぃ": "fi", "ふぇ": "fe", "ふぉ": "fo", "てぃ": "thi", "でぃ": "dhi", "うぃ": "wi", "うぇ": "we", "とぅ": "twu", "でゅ": "dhu", "うぉ": "who", "ぁ": "xa", "ぃ": "xi", "ぅ": "xu", "ぇ": "xe", "ぉ": "xo", "ゃ": "xya", "ゅ": "xyu", "ょ": "xyo", "ゔぁ": "va", "ゔぃ": "vi", "ゔぇ": "ve", "ゔぉ": "vo"})
def romaji(t):
    o = ""; i = 0
    while i < len(t):
        if t[i] == "ん": o += "nn"; i += 1; continue
        if t[i] == "っ":
            nx = K.get(t[i + 1:i + 3]) or K.get(t[i + 1:i + 2]) if i + 1 < len(t) else None
            if not nx or not nx[0].isalpha() or nx[0] in "aiueon": o += "xtu"; i += 1; continue
            o += nx[0]; i += 1; continue
        k = K.get(t[i:i + 2]) if i + 1 < len(t) else None
        if k and len(t[i:i + 2]) == 2: o += k; i += 2; continue
        k = K.get(t[i])
        if k is None:
            if t[i].isdigit(): k = t[i]
            else: return None
        o += k; i += 1
    return o
def english(rd, alts):
    """the keys and the expected texts when one word is typed in Latin letters (Exceldehyou...); None if there is none"""
    a = alts[0]
    if re.search(r"[A-Za-z]", rd): return None
    runs = [m.group() for m in re.finditer(r"[ァ-ヶー]+", a)]
    for w in runs:
        if w in EN and runs.count(w) == 1 and rd.count(hira(w)) == 1:
            e = EN[w]; k = rd.index(hira(w)); x, y = romaji(rd[:k]), romaji(rd[k + len(w):])
            if x is None or y is None: return None
            return x + e + y, [t.replace(w, e) for t in alts if t.count(w) == 1]
    for e, h in ABC.items():
        if re.search(r"(?<![A-Za-z])" + e + r"(?![A-Za-z])", a) and rd.count(h) == 1:
            k = rd.index(h); x, y = romaji(rd[:k]), romaji(rd[k + len(h):])
            if x is None or y is None: return None
            return x + e + y, [t for t in alts if e in t]

def digit_row(reading, alts):
    """-> keys, reading, expected (|| between spellings that are as good)"""
    a = next((x for x in alts if NUM.search(x)), None)
    if not a or re.search(r"[0-9０-９A-Za-z]", reading): return None
    q = digits(a, reading)
    if not q: return None
    more = {y[0] for y in (digits(x, reading) for x in alts) if y and y[1] == q[1]} - {q[0]}
    return romaji(q[1]) or "-", q[1], " || ".join([q[0]] + sorted(more))
def english_row(reading, alts):
    q = english(reading, alts)
    return (q[0], "*", " || ".join(q[1])) if q and q[1] and 3 <= len(q[0]) <= 80 else None
def slip_row(keys, expected):
    """-> keys with a capital at the start, keys"""
    if not re.match(r"[a-z]", keys) or re.search(r"[A-Z0-9]", keys) or len(keys) < 4: return None
    return (keys[0].upper() + keys[1:], "*", expected), (keys, "*", expected)
