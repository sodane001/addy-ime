"""Hiragana reading -> keystroke romaji (MS-IME/Mozc style typing). usage: python -I kana2romaji.py in.tsv out.txt
in.tsv: reading<TAB>expected ; out: romaji<TAB>reading<TAB>expected
"""
import sys

T = {}
base = {
 "あ":"a","い":"i","う":"u","え":"e","お":"o",
 "か":"ka","き":"ki","く":"ku","け":"ke","こ":"ko","が":"ga","ぎ":"gi","ぐ":"gu","げ":"ge","ご":"go",
 "さ":"sa","し":"si","す":"su","せ":"se","そ":"so","ざ":"za","じ":"zi","ず":"zu","ぜ":"ze","ぞ":"zo",
 "た":"ta","ち":"ti","つ":"tu","て":"te","と":"to","だ":"da","ぢ":"di","づ":"du","で":"de","ど":"do",
 "な":"na","に":"ni","ぬ":"nu","ね":"ne","の":"no",
 "は":"ha","ひ":"hi","ふ":"hu","へ":"he","ほ":"ho","ば":"ba","び":"bi","ぶ":"bu","べ":"be","ぼ":"bo",
 "ぱ":"pa","ぴ":"pi","ぷ":"pu","ぺ":"pe","ぽ":"po",
 "ま":"ma","み":"mi","む":"mu","め":"me","も":"mo","や":"ya","ゆ":"yu","よ":"yo",
 "ら":"ra","り":"ri","る":"ru","れ":"re","ろ":"ro","わ":"wa","を":"wo","ゔ":"vu",
 "ぁ":"xa","ぃ":"xi","ぅ":"xu","ぇ":"xe","ぉ":"xo","ゃ":"xya","ゅ":"xyu","ょ":"xyo","ゎ":"xwa",
 "ー":"-","、":",","。":".","！":"!","？":"?","・":"/","「":"[","」":"]",
}
T.update(base)
yoon = {"き":"ky","ぎ":"gy","し":"sy","じ":"zy","ち":"ty","ぢ":"dy","に":"ny","ひ":"hy","び":"by","ぴ":"py","み":"my","り":"ry"}
for k, c in yoon.items():
    for s, v in (("ゃ","a"),("ゅ","u"),("ょ","o")):
        T[k + s] = c + v
for k, c in (("し","sy"),("じ","zy"),("ち","ty")):
    T[k + "ぇ"] = c + "e"
special = {"ふぁ":"fa","ふぃ":"fi","ふぇ":"fe","ふぉ":"fo","てぃ":"thi","でぃ":"dhi","とぅ":"twu","どぅ":"dwu",
           "うぃ":"wi","うぇ":"we","うぉ":"who","ゔぁ":"va","ゔぃ":"vi","ゔぇ":"ve","ゔぉ":"vo","いぇ":"ye",
           "つぁ":"tsa","てゅ":"thu","でゅ":"dhu","ふゅ":"fyu","くぁ":"qa"}
T.update(special)
# Hepburn-style typing (what most users actually type)
T.update({"し":"shi","ち":"chi","つ":"tsu","ふ":"fu","じ":"ji",
          "しゃ":"sha","しゅ":"shu","しょ":"sho","ちゃ":"cha","ちゅ":"chu","ちょ":"cho",
          "じゃ":"ja","じゅ":"ju","じょ":"jo","しぇ":"she","ちぇ":"che","じぇ":"je"})


def conv(s):
    out, i = [], 0
    while i < len(s):
        if s[i] == "ん":
            nxt = s[i + 1] if i + 1 < len(s) else ""
            out.append("nn" if (nxt == "" or nxt in "あいうえおやゆよなにぬねのん" or nxt in "、。！？ー") else "n")
            i += 1
            continue
        if s[i] == "っ":
            j = i + 1
            r = T.get(s[j:j + 2]) or T.get(s[j:j + 1])
            if r and r[0] not in "aiueon-,.!?/[]x":
                out.append(r[0]); i += 1; continue
            out.append("xtu"); i += 1; continue
        if s[i:i + 2] in T:
            out.append(T[s[i:i + 2]]); i += 2; continue
        if s[i] in T:
            out.append(T[s[i]]); i += 1; continue
        out.append(s[i]); i += 1  # digits / ascii pass through
    return "".join(out)


if __name__ == "__main__":
    src, dst = sys.argv[1], sys.argv[2]
    cat = "misc"
    seen = set()
    with open(dst, "w", encoding="utf-8", newline="\n") as f:
        for path in src.split(","):
            for line in open(path, encoding="utf-8-sig"):
                line = line.rstrip("\r\n")
                if line.startswith("#="):
                    cat = line[2:].strip(); continue
                if not line or line.startswith("#"):
                    continue
                r, e = line.split("\t")[:2]
                if r in seen:
                    continue
                seen.add(r)
                f.write(f"{conv(r)}\t{r}\t{e}\t{cat}\n")
