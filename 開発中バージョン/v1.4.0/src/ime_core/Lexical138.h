#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string_view>
#include "Notation138.h"

// v1.3.8. Compare attested spellings in the same inflection. A cue may
// express a grammatical role (for instance a direct object), be attached
// to the left or right of the stem, or provide a more distant topic.
namespace AddyLexical138 {

using View = std::wstring_view;
struct Cue   { uint16_t word; uint8_t role, flags; };
struct Form  { uint16_t surface, first, count; };
struct Group { uint16_t reading, tail, first, count; };
struct Stem  { wchar_t initial; uint16_t group, form; };

#include "Lexical138Data.inc"

inline View Word(uint16_t id) {
    const auto* p = kWords[id >> 12] + (id & 4095);
    return {p+1, static_cast<size_t>(*p)};
}

inline bool IsNounChar(wchar_t c) {
    return (c >= L'一' && c <= 0x9fff) || c == L'々' ||
           (c >= L'ァ' && c <= L'ヺ') || c == L'ー';
}
inline bool Starts(View s, View prefix) { return s.substr(0,prefix.size()) == prefix; }
inline bool Ends(View s, View suffix) {
    return s.size() >= suffix.size() && s.substr(s.size()-suffix.size()) == suffix;
}

// A role must occur on the left. Do not carry it over another predicate
// or another noun in the same role. Single kanji do not match a suffix.
inline int Role(View l, View word, View particles) {
    size_t i = l.size();
    while (i > 0 && l.size()-i <= 7) {
        const auto c = l[--i];
        if (particles.find(c) != View::npos) {
            // A medial は in an unbroken kana sequence can be part of
            // the word itself (絵はがき). Do not infer a topic there.
            if (c==L'は' && i+1<l.size() && !IsNounChar(l[i+1])) break;
            const bool fits = Ends(l.substr(0,i), word) &&
                (word.size()>1 || i<=1 || !IsNounChar(l[i-2]));
            if (fits) return l.size()-i <= 2 ? 9 : 7;
            if (c != L'の') break;
        }
        if (View(L"、。てるば").find(c) != View::npos || Starts(l.substr(i),L"ない") ||
            Starts(l.substr(i), L"って") || Starts(l.substr(i), L"った") ||
            Starts(l.substr(i), L"たら") || Starts(l.substr(i), L"よう") ||
            Starts(l.substr(i), L"ずに") || Starts(l.substr(i), L"ので") ||
            Starts(l.substr(i), L"ながら") || Starts(l.substr(i), L"けれど") ||
            Starts(l.substr(i), L"から") || Starts(l.substr(i), L"ため")) break;
    }
    return 0;
}

inline int Nearby(View context, View word, bool left) {
    const auto i = left ? context.rfind(word) : context.find(word);
    if (i == View::npos) return 0;
    const size_t j = i+word.size();
    if (word.size()==1 && ((i && IsNounChar(context[i-1])) ||
        (j<context.size() && IsNounChar(context[j])))) return 0;
    const auto gap = left ? context.substr(j) : context.substr(0,i);
    const size_t d = gap.size() + 5*static_cast<size_t>(std::count(gap.begin(),gap.end(),L'、'));
    return d<=9 ? 6 : d<=15 ? 5 : d<=23 ? 3 : 1;
}

// A transitive verbal noun may be converted after committing its
// direct object. Require adjacency and a continuation of する. A topic
// elsewhere in the committed text cannot change the next choice.
inline bool Object(View left, View right, View word) {
    if (left.empty() || left.back()!=L'を') return false;
    left.remove_suffix(1);
    if (!Ends(left,word) || (word.size()==1 && left.size()>1 && IsNounChar(left[left.size()-2])))
        return false;
    return right.empty() || Starts(right,L"し") || Starts(right,L"する") ||
           Starts(right,L"すれ") || Starts(right,L"すべ") || Starts(right,L"せず") ||
           Starts(right,L"せぬ") || Starts(right,L"させ") || Starts(right,L"でき");
}

inline bool DirectObject(const Form& form, View left, View right) {
    for (size_t i=form.first; i<form.first+form.count; ++i) {
        const auto& cue=kCues[i];
        if (cue.flags==32 && Object(left,right,Word(cue.word))) return true;
    }
    return false;
}

// A bare suffix (機, 器, 材, 剤) is too short to decide by topic.
// Require an explicit preceding stem, then leave that stem out of the
// topic vote. This works for both 微分器に and the split 微分 | 器に.
inline bool RemoveStem(const Form& form, View& left) {
    size_t width=0;
    for (size_t i=form.first; i<form.first+form.count; ++i) {
        const auto& cue=kCues[i];
        if (!(cue.flags&1)) continue;
        const View stem=Word(cue.word);
        if (stem.size()>width && Ends(left,stem)) width=stem.size();
    }
    left.remove_suffix(width);
    return width!=0;
}

inline int Support(const Form& form, View left, View right, bool calibrated=false, bool suffix=false) {
    if (suffix && !RemoveStem(form,left)) return 0;
    // One word can appear in several classes or both as a topic and
    // as an argument. Only the strongest occurrence of that word counts.
    struct Match { uint16_t word{}; int value{}; };
    Match best[3]{};
    for (size_t i=form.first; i<form.first+form.count; ++i) {
        const auto& cue = kCues[i];
        if (suffix && (cue.flags&1)) continue;
        const View word = Word(cue.word);
        int value;
        if (cue.flags&1) value = Ends(left,word) ? 9 : 0;
        else if (cue.flags&2) value = Starts(right,word) ? 9 : 0;
        else if (cue.flags&32) value = Object(left,right,word) ? 9 : 0;
        else if (cue.role) value = Role(left,word,kRoles[cue.role]);
        else value = (std::max)(Nearby(left,word,true),Nearby(right,word,false));
        if (!value) continue;
        if (cue.flags&8) return 0;
        if (cue.flags&4) value -= 4;
        if (calibrated && (cue.flags&16)) value -= 6;
        if (value <= best[2].value) continue;
        size_t j = best[0].word==cue.word ? 0 : best[1].word==cue.word ? 1 : 2;
        if (value <= best[j].value) continue;
        best[j] = {cue.word,value};
        while (j && best[j].value > best[j-1].value) {
            std::swap(best[j],best[j-1]);
            --j;
        }
    }
    return best[0].value + (std::min)(3,best[1].value) + (std::min)(3,best[2].value);
}

inline const Stem* First(wchar_t ch) {
    return std::lower_bound(std::begin(kStems),std::end(kStems),ch,
        [](const Stem& entry, wchar_t key) { return entry.initial < key; });
}

inline size_t Position(View prefix, View spelling, View suffix, const View* items, size_t count) {
    for (size_t k=1; k<count; ++k) {
        const auto text = items[k];
        if (text.size()==prefix.size()+spelling.size()+suffix.size() &&
            Starts(text,prefix) && Ends(text,suffix) &&
            text.substr(prefix.size(),spelling.size())==spelling) return k;
    }
    return 0;
}

// When two different objects have the same reading, a clue in the
// other predicate may point to the wrong one. Detect an independent
// occurrence, not a kanji buried in a compound or at a word ending.
inline bool Mentions(const Group& group, View context) {
    for (size_t i=group.first; i<group.first+group.count; ++i) {
        const auto term=Word(kForms[i].surface);
        size_t pos=0;
        while ((pos=context.find(term,pos))!=View::npos) {
            const auto end=pos+term.size();
            if ((!pos || !IsNounChar(context[pos-1])) &&
                (end==context.size() || View(L"はがをにのでとへやも、。").find(context[end])!=View::npos)) return true;
            ++pos;
        }
    }
    return false;
}

// A directly attached case particle and predicate may disambiguate
// repeated nouns independently (橋を渡る, 箸を洗う). Require exactly
// one local sense. A weak or ambiguous clue may veto but cannot win.
inline size_t LocalPredicate(const Group& group, View right) {
    size_t selected=std::size(kForms);
    bool trusted=false;
    for (size_t i=group.first; i<group.first+group.count; ++i) {
        const auto& form=kForms[i];
        for (size_t j=form.first; j<form.first+form.count; ++j) {
            const auto& cue=kCues[j];
            if (!(cue.flags&2)) continue;
            const auto label=Word(cue.word);
            if (label.size()<2 || View(L"がをにで").find(label[0])==View::npos ||
                (!IsNounChar(label[1]) && label.size()<3) || !Starts(right,label)) continue;
            if ((cue.flags&8) || (selected!=std::size(kForms) && selected!=i)) return std::size(kForms);
            selected=i;
            if (!(cue.flags&(4|16))) trusted=true;
        }
    }
    return trusted ? selected : std::size(kForms);
}

struct Decision {
    size_t index = 0;     // zero keeps the incumbent
    int score = 0;        // strongest clue plus at most two corroborating clues
    int margin = 0;       // over every other sense, including absent candidates
    bool literal = false; // full reading is the listed stem plus unchanged kana
};

// 'whole' is the sentence with items[0] at 'offset'. Do not generate
// text, splice candidates, or change a particle or conjugation.
inline Decision Choose(View reading, View whole, size_t offset, const View* items, size_t count, int mode, bool committed=false) {
    Decision best;
    if (count<2 || offset>whole.size() || !Starts(whole.substr(offset),items[0])) return best;
    const View original = items[0];
    for (size_t i=0; i<original.size(); ++i) {
        if (!IsNounChar(original[i])) continue;
        for (auto p=First(original[i]); p!=std::end(kStems) && p->initial==original[i]; ++p) {
            const auto& group = kGroups[p->group];
            const View from = Word(kForms[p->form].surface);
            if (!Starts(original.substr(i),from)) continue;
            const View before = original.substr(0,i), after = original.substr(i+from.size());
            const View tail = Word(group.tail);
            const bool suffix = tail==L"S";
            if (!suffix && reading.size()<2) continue;
            const bool verb = !suffix && tail!=L"N" && tail!=L"C";
            if (verb) {
                if (!(mode&2) || after.empty() || tail.find(after.front())==View::npos) continue;
                if (!before.empty() && View(L"をがにでとはもへから").find(before.back())==View::npos) continue;
            } else if (!(mode&1)) continue;
            const bool compound = (!before.empty() && IsNounChar(before.back())) ||
                                  (!after.empty() && IsNounChar(after.front()));
            if (compound && tail!=L"C" && !suffix) continue;
            const View yomi = Word(group.reading);
            if (reading.find(yomi)==View::npos) continue;
            const bool plain = Ends(reading,after) &&
                Ends(reading.substr(0,reading.size()-after.size()),yomi);
            if (committed && (verb || suffix || !plain || !before.empty())) continue;
            if (suffix && (!plain || !std::all_of(after.begin(),after.end(),
                [](wchar_t c) { return c>=L'ぁ' && c<=L'ゖ'; }))) continue;
            if (plain) {
                const View head = reading.substr(0,reading.size()-yomi.size()-after.size());
                if (before.empty()!=head.empty() || (head!=before &&
                    std::none_of(before.begin(),before.end(),IsNounChar))) continue;
            } else if (yomi.size()<2 || (before.empty() && !Starts(reading,yomi))) continue;

            // Most clauses have no competing member of this group.
            bool competing = false;
            for (size_t j=group.first; j<group.first+group.count; ++j)
                if (j!=p->form && Position(before,Word(kForms[j].surface),after,items,count)) {
                    competing = true;
                    break;
                }
            if (!competing) continue;
            const View left = whole.substr(0,offset+i);
            const View right = whole.substr(offset+i+from.size());
            // A free noun does not replace a suffix such as 自体 or 以外
            // merely because the converter split off the preceding noun.
            if (tail==L"N" && !left.empty() && IsNounChar(left.back())) continue;
            if (suffix && (left.empty() || !IsNounChar(left.back()) ||
                           (!right.empty() && IsNounChar(right.front())))) continue;
            if (!committed && !verb && !suffix && !compound && plain && before.empty() &&
                (Mentions(group,left) || Mentions(group,right))) {
                const size_t direct=LocalPredicate(group,right);
                if (direct<std::size(kForms)) {
                    const auto variant=Word(kForms[direct].surface);
                    const auto rank=Position(before,variant,after,items,count);
                    if (direct!=p->form && rank>0 && rank<5 && Support(kForms[direct],left,right,true)>=9)
                        return {rank,9,9,true};
                    continue;
                }
            }
            size_t winner = p->form;
            int high=0, second=0;
            for (size_t j=group.first; j<group.first+group.count; ++j) {
                const int score = Support(kForms[j],left,right,false,suffix);
                if (score>high) {
                    second=high; high=score; winner=j;
                } else second=(std::max)(second,score);
            }
            const int margin = high-second;
            if (winner==p->form || margin<4 || margin<=best.margin) continue;
            const auto to = Word(kForms[winner].surface);
            const size_t k = Position(before,to,after,items,count);
            if (!k || (k>=5 && (verb || suffix || committed))) continue;
            if (committed && !DirectObject(kForms[winner],left,right)) continue;
            int need = (k<=2 ? 6 : 7) + int(compound && !suffix) + int(!plain);
            if (verb) need=(std::max)(need,7);
            else if (!suffix && (from.size()==1 || to.size()==1)) need=(std::max)(need,10);
            if (k>=5) need=(std::max)(need,9);
            if (high<need) continue;

            // The sentence can deliberately contain two homophones, as
            // in "講座の費用を口座から". Do not collapse the pair.
            const auto repeated = [&](View text) {
                size_t j=0;
                while ((j=text.find(to,j))!=View::npos) {
                    if (!verb || (j+to.size()<text.size() &&
                        tail.find(text[j+to.size()])!=View::npos)) return true;
                    ++j;
                }
                return false;
            };
            if (repeated(left) || repeated(right)) continue;
            // Keep the raw scores as a veto. Weakening an ambiguous clue
            // must not make a different, previously losing form eligible.
            const int safe = Support(kForms[winner],left,right,true,suffix);
            if (safe>=need && safe-second>=(k>=5 ? 8 : 4) && safe-second>best.margin)
                best = {k,safe,safe-second,plain && before.empty()};
        }
    }
    return best;
}

} // namespace AddyLexical138
