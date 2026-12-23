#pragma once
#include <string>
#include <string_view>
#include <unordered_set>

// v1.2.10 (ADDY_TUNE mix1210): English words typed inside a Japanese sentence with the Shift key (Exceldehyouwotsukuru).
// DictionaryEngine::SplitMixed1210() decides where the English word ends. The big word list (addy_en.bin) holds so many strings
// (bush, updated, appd, camerade) that being in it says little; the words people do write in Japanese sentences are listed here.
namespace AddyMixed {

inline bool CommonEnglish(const std::wstring& lower) {
    static const std::unordered_set<std::wstring> kWords = [] {
        static const wchar_t* const kText =
            // office, computers
            L"excel word powerpoint outlook access teams zoom slack notion office onenote onedrive sharepoint copilot chatgpt claude gemini openai google gmail "
            L"chrome edge safari firefox windows mac linux ubuntu android iphone ipad imac macbook airpods apple microsoft amazon aws azure adobe photoshop illustrator "
            L"acrobat canva figma miro trello asana jira confluence github gitlab git docker kubernetes python java javascript typescript ruby rust swift kotlin php html css "
            L"react vue angular node npm sql mysql postgres redis linux bash shell terminal vscode visual studio code cursor unity unreal blender addy "
            L"app apps application data database file files folder folders server servers system systems network cloud web website site sites page pages home homepage link links "
            L"url mail mails email message messages chat call video movie music photo photos image images camera monitor keyboard mouse printer scanner router modem "
            L"bluetooth cable adapter charger battery memory storage disk drive driver usb laptop desktop tablet phone smartphone screen display button icon menu tab window windows "
            L"password account login logout signin signup user users admin id profile setting settings config option options default custom plugin extension theme font "
            L"download upload update upgrade install uninstall setup backup restore reset restart reboot start stop pause play save load open close copy paste cut undo redo "
            L"delete insert edit editor view preview print search find replace select enter escape shift control ctrl alt space "
            L"bug bugs error errors warning debug test tests testing build release version commit push pull merge branch issue issues review reviews request response api sdk "
            L"framework library module package class function method object array string integer float boolean null true false loop script log logs "
            L"project projects task tasks team member members leader manager meeting meetings schedule calendar plan plans planning report reports presentation slide slides "
            L"document documents doc docs note notes memo list lists table chart graph sheet spreadsheet form format template sample draft final copy design designer "
            L"service services support customer client clients business company sales marketing market brand product products price sale campaign event events news blog "
            L"job work office remote home training seminar workshop webinar survey feedback agenda budget cost profit target goal goals kpi "
            // every day
            L"bus taxi train car bike hotel cafe restaurant bar shop store super market mall park station airport ticket tickets tour trip travel map passport "
            L"coffee tea beer wine whisky water juice milk bread cake chocolate cookie cookies ice cream pizza pasta salad soup steak hamburger burger lunch dinner breakfast "
            L"party wedding birthday christmas halloween valentine new year summer winter spring autumn holiday vacation weekend "
            L"live concert drama anime manga comic comics game games gamer player card cards book books magazine song songs album band rock pop jazz piano guitar bass drum "
            L"soccer football baseball tennis golf basketball volleyball swimming running yoga gym fitness dance ski snowboard "
            L"fashion style size color black white red blue green pink gold silver dress shirt jacket coat pants shoes bag bags watch ring perfume makeup cosmetics "
            L"love life heart dream star sun moon sky sea ocean mountain river flower tree cat dog bird baby girl boy man woman men women lady family friend friends "
            L"good nice great best top hot cool cute happy lucky free big small long short high low fast slow easy hard simple special limited premium standard basic "
            L"yes no ok hello hi bye thanks thank sorry please welcome start end stop go next back up down left right in out on off all one two three "
            L"art artist model fan fans idol member stage show tv radio podcast channel stream streaming live online offline "
            L"room house door kitchen bath toilet bed table chair desk light lamp "
            L"english japanese japan tokyo osaka kyoto america china korea london paris new york hawaii "
            L"school university college teacher student lesson class course exam grade level lab science math history "
            L"health care medical doctor hospital nurse clinic mask vaccine "
            L"money cash credit debit bank point points coupon gift card pay paypay suica pasmo visa mastercard paypal "
            // services, brands
            L"line youtube twitter instagram facebook tiktok discord twitch netflix hulu disney spotify pinterest reddit linkedin threads bluesky qiita zenn note pixiv "
            L"nintendo switch playstation xbox steam minecraft pokemon fortnite apex valorant splatoon mario zelda kindle echo alexa siri uber airbnb starbucks "
            L"sony panasonic toyota honda nissan mazda subaru tesla bmw benz audi ferrari nike adidas puma uniqlo gucci chanel prada dior rolex omega ikea "
            L"nvidia intel amd dell asus lenovo samsung galaxy pixel xperia "
            L"google maps earth meet classroom drive docs sheets slides forms keep "
            // more words of the office and the net
            L"ai ml it pc tv cd dvd sns dm pdf ppt csv xml json yaml png jpg jpeg gif svg mp os ui ux ip vpn lan wan dns http https ssh ftp ssl gpu cpu ram ssd hdd "
            L"crm erp hr pr ir qa faq pos rpa saas paas iaas iot vr ar mr nft gps atm etm "
            L"live chat bot bots agent agents prompt prompts token tokens model models machine learning deep neural robot robots sensor engine tool tools kit "
            L"hash tag hashtag follow follower followers like likes share comment comments reply post posts story stories reel reels short shorts trend trends "
            L"zip rar exe bat cmd dll ini txt md readme license "
            L"open source software hardware firmware kernel driver drivers boot bios port ports firewall proxy cache cookie session "
            L"front frontend backend back end full stack dev ops devops deploy deployment staging production sandbox demo beta alpha "
            L"scrum sprint agile kanban backlog ticket epic milestone roadmap gantt "
            L"check checklist todo done draft pending approved rejected ready active inactive public private internal external "
            L"summary overview detail details introduction conclusion reference appendix figure "
            L"input output export import sync async batch queue stack thread process job cron "
            L"push notification notifications alert alerts badge banner popup modal dialog sidebar header footer navbar "
            L"wi fi wifi hdmi typec nfc qr barcode touch face pin code "
            L"bye good morning night evening afternoon "
            L"rule rules guide guideline manual policy security privacy safety risk compliance audit "
            L"contract invoice receipt order orders delivery shipping stock inventory supplier vendor partner partners sponsor "
            L"interview resume career recruit intern "
            L"energy power electric solar gas oil water air wind fire earth ";
        std::unordered_set<std::wstring> s;
        for (const wchar_t* p = kText; *p;) {
            const wchar_t* q = p;
            while (*q && *q != L' ') ++q;
            if (q > p) s.emplace(p, (size_t)(q - p));
            p = *q ? q + 1 : q;
        }
        return s;
    }();
    return kWords.count(lower) != 0;
}

// Aさん, B社, Cクラス, O型, T シャツ: what follows a single capital letter (Kana).
// (sure: with a particle or nothing after it, so that Asanto is A さんと, not a slip of the Shift key; not お産 or 移転)
inline bool AfterLetter(std::wstring_view kana, bool sure = false) {
    if (sure) {
        for (const std::wstring_view w : {L"さん", L"くん", L"ちゃん", L"ちーむ", L"くらす", L"らんく", L"こーす", L"ぐるーぷ", L"ぶろっく", L"がた", L"しゃ", L"ぐみ", L"はん", L"ぷらん", L"ぱたーん", L"たいぷ"}) {
            if (kana.substr(0, w.size()) != w) continue;
            const std::wstring_view a = kana.substr(w.size());
            if (a.empty() || std::wstring_view(L"はがをにのでともやか、。！？").find(a[0]) != std::wstring_view::npos || a.substr(0, 2) == L"です" || a.substr(0, 2) == L"だっ") return true;
        }
        return false;
    }
    for (const std::wstring_view w : {L"さん", L"くん", L"ちゃん", L"ちーむ", L"くらす", L"らんく", L"こーす", L"ぐるーぷ", L"ぶろっく", L"がた", L"しゃ", L"てん", L"ぐみ", L"あん", L"とう", L"きゅう",
                                      L"だん", L"めろ", L"しゃつ", L"ばん", L"ち", L"ちてん", L"せき", L"でぐち", L"かっぷ", L"どらいぶ", L"ぷらん", L"ぱたーん", L"たいぷ", L"ぼたん", L"くん", L"せん", L"めん", L"れつ"})
        if (kana.substr(0, w.size()) == w) return true;
    return false;
}

// Can this follow an English word (Anime|の二期, Todo|に入れる; not Todo|いた箱を, Hash|いった距離を)?
inline bool AfterWord(std::wstring_view kana) {
    if (kana.empty() || std::wstring_view(L"はがをにでとものへや、。！？!?").find(kana[0]) != std::wstring_view::npos) return true;
    for (const std::wstring_view w : {L"です", L"だ", L"って", L"から", L"まで", L"より", L"など", L"なら", L"か", L"さん", L"する", L"し", L"ちゅう", L"かい", L"よう", L"ばん", L"しゃ", L"げんご"})
        if (kana.substr(0, w.size()) == w) return true;
    return false;
}

// The Kanji after a single letter: O型 (not O方), A組, B班, C棟.
inline void PolishAfterLetter(const std::wstring& reading, std::wstring& text) {
    struct Row { std::wstring_view reading, text; };
    static constexpr Row kRows[] = {{L"がた", L"型"}, {L"ぐみ", L"組"}, {L"はん", L"班"}, {L"とう", L"棟"}, {L"だん", L"段"}, {L"ばん", L"番"}, {L"せき", L"席"}, {L"てん", L"点"}, {L"あん", L"案"}, {L"しゃ", L"社"}, {L"せん", L"線"}, {L"れつ", L"列"}};
    static constexpr std::wstring_view kAfter[] = {L"", L"は", L"が", L"を", L"に", L"の", L"で", L"と", L"も", L"や", L"から", L"まで", L"です", L"だ", L"か", L"では", L"でも", L"より", L"との", L"への", L"だけ", L"ですか", L"なので", L"だから"};
    for (const Row& row : kRows) {
        if (reading.compare(0, row.reading.size(), row.reading) != 0) continue;
        const std::wstring_view after = std::wstring_view(reading).substr(row.reading.size());
        for (const std::wstring_view a : kAfter) if (after == a) { text = std::wstring(row.text) + std::wstring(after); return; }
    }
}

// iPhone, iPad, macOS, eSIM: English words that begin with small letters. The number of small letters before the capital at `p`, or 0.
inline size_t SmallHead(std::wstring_view raw, size_t p) {
    struct Head { std::wstring_view small, rest; };
    static constexpr Head kHeads[] = {
        {L"i", L"Phone"}, {L"i", L"Pad"}, {L"i", L"OS"}, {L"i", L"Cloud"}, {L"i", L"Mac"}, {L"i", L"Message"}, {L"i", L"Tunes"}, {L"i", L"Pod"}, {L"i", L"Movie"}, {L"i", L"Photo"},
        {L"mac", L"OS"}, {L"e", L"SIM"}, {L"e", L"Bay"}, {L"e", L"Sports"}, {L"e", L"KYC"}, {L"x", L"AI"}, {L"d", L"TV"}, {L"d", L"ポイント"}, {L"au", L"PAY"}, {L"m", L"RNA"}, {L"p", L"H"}, {L"py", L"Torch"}};
    for (const auto& h : kHeads)
        if (p >= h.small.size() && raw.substr(p - h.small.size(), h.small.size()) == h.small && raw.substr(p, h.rest.size()) == h.rest &&
            !(p > h.small.size() && raw[p - h.small.size() - 1] >= L'A' && raw[p - h.small.size() - 1] <= L'Z'))
            return h.small.size();
    return 0;
}

}  // namespace AddyMixed
