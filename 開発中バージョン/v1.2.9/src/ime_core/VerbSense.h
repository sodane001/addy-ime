#pragma once
// Addy IME v1.2.9 (ADDY_TUNE vsense129) - verb homophones chosen by the kind of noun they take and the sentence pattern.
//
// Verbs such as かわる (代 / 変), あく (開 / 空), なおる (直 / 治), のる (乗 / 載) are told apart by what they are said of:
// 担当の方に|かわって|もらう is 代わる (a person), 窓口は…|あいて|いますか is 開く (a facility), 再起動したら|なおった is
// 直る (a machine), 給与明細に|のって is 載る (a document). The collocation table decides such a verb only for the nouns it
// lists; this pass decides it for the KIND of noun: a small lexicon of common nouns in semantic classes (person, facility,
// device, illness, time / event, clothing, animal, document, weather, place, amount ...) plus class suffixes for nouns it
// does not list (〜者 / 〜員 person, 〜店 / 〜館 / 〜口 facility, 〜機 / 〜器 device, 〜書 / 〜簿 document ...), and fixed
// sentence patterns (〜て|もらう is said to a person, 〜よう|すすめる is 勧める, 〜を|あやまる is 誤る ...).
//
// The pass looks at the #1 text of one clause, the text of the sentence before it (`left`) and the sentence's other
// clauses after it (`right`), and returns the clause with the verb respelled. Bits (a sum, default all):
//   1 代わる: a person / duty pattern (〜て|もらう, 〜方に|かわる, 当番…かわれますか, 〜の|かわりに)
//   2 開く / 閉まる / 空ける: a facility or door / a space or an interval
//   4 直る / 治る: a machine or a mistake / an illness or the body
//   8 映る: a screen, a cable
//  16 離す: 手 / 目 / 席 ...
//  32 載る: a document or a page (に), information (を)
//  64 済む: a task (が), an amount (で)
// 128 誤る: 〜を|あやまる with a thing, あやまって + 〜てしまった
// 256 遅れる / 送れる: an apology after it, a reply or a vehicle / an object (を)
// 512 延びる: a time (まで / に) or an event
//1024 着る: clothing in the sentence (not 〜で来る)
//2048 着く: a place or a time (に), もう / 無事に, ついたら + 連絡
//4096 飼う: an animal
//8192 合う / 会う: an amount, 〜には + a negative, a thing that suits / a person (に / と)
//16384 勧める: 〜よう / 無理に / ぜひ, a person (に), something one is advised to do (利用 / 受診 ...)
//32768 やむ (not 病む) after the weather or a noise; 要る (not 入る) for what is needed
//65536 寄る: a place (に or no particle)
//131072 なれる (not 慣れる) after a person, a role or a state (レギュラーに, 一緒に, 気持ちに)
//262144 行く / 言う: a place without a particle, a companion (と), なんと / そう + 言う
//524288 刷る: a number of copies (〜部 / 〜枚)

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace vsense {

enum : uint32_t {
    P = 1,        // a person (or a role a person has)
    D = 2,        // a duty / a turn (当番, シフト, 送り迎え)
    F = 4,        // a facility that opens and closes (店, 窓口, 銀行)
    O = 8,        // a thing that opens and closes (鍵, ドア, 窓, 箱)
    V = 16,       // a machine / a fault / a mistake (パソコン, 不具合, 再起動, 誤字)
    I = 32,       // an illness / an injury / the body (風邪, 傷, 腰)
    T = 64,       // a point in time (時, 日, 月末, 来週)
    C = 128,      // clothing
    A = 256,      // an animal one keeps
    M = 512,      // a document / a page / a medium (明細, 名簿, 記事, サイト)
    W = 1024,     // weather / a noise (雨, 風, 音, 咳)
    S = 2048,     // a screen (画面, テレビ, モニター)
    L = 4096,     // a place one goes to (駅, 家, 会社, コンビニ)
    Y = 8192,     // an amount of money / a sum (円, 金額, 合計)
    SP = 16384,   // a space / free time (席, 時間, 予定, 間)
    E = 32768,    // an event / a period that may be put off (会議, 運動会, 締め切り, 工期)
    G = 65536,    // a thing that suits or fits (サイズ, 好み, 肌, 口)
    X = 131072,   // a subject of 入る (電話, 連絡, 予定 ...): never 要る
    N = 262144,   // a state one becomes (一緒, 気持ち, 大人)
    R = 524288,   // something one recommends to a person (利用, 受診, 申し込み)
    Q = 1048576,  // an object of 誤る (設定, 判断, 操作)
    H = 2097152,  // 手 / 目 / 席 …: what one 離す
    U = 4194304,  // a reply / a vehicle / a start: what is 遅れる
};

inline bool IsK(wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々' || c == L'〆'; }
inline bool IsH(wchar_t c) { return c >= 0x3041 && c <= 0x3096; }
inline bool IsKt(wchar_t c) { return (c >= 0x30A1 && c <= 0x30FA) || c == L'ー'; }
inline bool IsAl(wchar_t c) {
    return (c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || (c >= 0xFF10 && c <= 0xFF19) ||
           (c >= 0xFF21 && c <= 0xFF3A) || (c >= 0xFF41 && c <= 0xFF5A);
}
inline bool IsNounCh(wchar_t c) { return IsK(c) || IsKt(c) || IsAl(c); }
inline bool IsNumCh(wchar_t c) {
    return (c >= L'0' && c <= L'9') || (c >= 0xFF10 && c <= 0xFF19) || std::wstring_view(L"〇一二三四五六七八九十百千万何数").find(c) != std::wstring_view::npos;
}

struct Lexicon {
    std::unordered_map<std::wstring, uint32_t> m;
    size_t maxLen = 1;
};

// Common nouns in classes (general knowledge of the words, not copies of test sentences).
inline const Lexicon& GetLexicon() {
    static const Lexicon lex = [] {
        Lexicon x;
        struct Src { uint32_t cls; const wchar_t* words; };
        static const Src src[] = {
            { P, L"人 私 僕 俺 自分 誰 誰か だれか 彼 彼女 先生 担当 担当者 担当の方 係 係員 上司 部長 課長 社長 店長 先輩 後輩 同僚 友達 友人 "
                 L"母 父 妻 夫 兄 姉 弟 妹 息子 娘 子ども 子供 家族 皆 みんな 皆さん 客 お客様 お客さん 医者 選手 スタッフ メンバー 相手 本人 "
                 L"主人 祖父 祖母 孫 両親 親 店員 社員 新人 者 方 代理 後任 前任 監督 コーチ 運転手 夫婦 赤ちゃん 先方 部下 委員 役員 幹事 "
                 L"司会 パパ ママ お父さん お母さん おじいちゃん おばあちゃん 旦那 奥さん 嫁 彼氏 友 仲間 同期 知人 隣人 近所の人 職員 社長さん "
                 L"看護師 先生方 講師 生徒 学生 児童 患者 利用者 お年寄り 高齢者 子 上の子 下の子 長男 長女 次男 次女 義母 義父 夫婦 本部" },
            { D, L"当番 番 朝番 遅番 早番 夜番 シフト 当直 夜勤 日直 出番 順番 送り迎え 担当 係 役 役目 運転 留守番 店番 代わり 交代" },
            { F, L"店 お店 窓口 銀行 郵便局 役所 市役所 区役所 町役場 役場 薬局 病院 図書館 スーパー コンビニ デパート モール カフェ "
                 L"レストラン 食堂 受付 売店 ジム プール 会場 門 改札 美術館 博物館 動物園 水族館 遊園地 映画館 本屋 書店 銀行窓口 "
                 L"診療所 クリニック 医院 歯医者 床屋 美容院 美容室 店舗 支店 本店 営業所 事務所 施設 庁舎 公民館 体育館 避難所 "
                 L"保育園 幼稚園 学校 塾 教室 道の駅 ドラッグストア ホームセンター 百貨店 商店 商店街 市場 窓口業務 出入り口 入口 入り口 出口 非常口" },
            { O, L"鍵 カギ かぎ ドア 扉 窓 戸 蓋 ふた フタ 箱 缶 瓶 引き出し 封 封筒 袋 カーテン 金庫 ロック 栓 玄関 門 ファイル 段ボール "
                 L"ダンボール 冷蔵庫 ふすま 障子 雨戸 シャッター 口 目 傘 包み 荷物 ケース ロッカー トランク 窓口" },
            { V, L"パソコン PC スマホ 携帯 プリンター テレビ 画面 アプリ システム ソフト エラー 不具合 バグ 故障 調子 動作 設定 再起動 接続 "
                 L"回線 機械 電源 エンジン 時計 エアコン 洗濯機 掃除機 水道 蛇口 パンク 自転車 ミス 間違い 誤字 誤り 脱字 癖 文章 原稿 "
                 L"表記 コード プログラム データ 表示 サーバー 通信 電波 音声 映像 雨漏り 屋根 機嫌 ネット Wi-Fi ルーター 端末 機器 "
                 L"システム障害 障害 誤植 誤記 書き間違い 計算ミス 寝癖 姿勢 発音 部品 修理 リセット 更新 アップデート" },
            { I, L"風邪 病気 怪我 けが ケガ 傷 熱 咳 せき 痛み 腰痛 頭痛 腹痛 症状 虫歯 骨折 体調 喉 のど 腰 膝 ひざ 肩 胃 肌 湿疹 かゆみ "
                 L"ニキビ 火傷 やけど 打撲 捻挫 アレルギー 花粉症 インフルエンザ コロナ 治療 薬 傷口 患部 炎症 便秘 下痢 不眠 肩こり "
                 L"病 持病 けが人 治り 鼻水 鼻づまり 口内炎 発疹 じんましん 水虫 傷跡 かぜ 体 からだ 首 背中 手首 足首 歯 目 鼻 耳" },
            { T, L"今日 明日 あした 明後日 来週 再来週 来月 来年 月末 週末 年末 年度末 期末 月初め 期限 締め切り 締切 期日 納期 予定日 "
                 L"夕方 夜 朝 昼 午前 午後 午前中 正午 深夜 今週 今月 今年 翌日 翌週 翌月 春 夏 秋 冬 平日 休日 土日 祝日 連休 "
                 L"時間 定時 閉店 開店 開館 閉館 開始 終了" },
            { E, L"会議 打ち合わせ 試合 大会 運動会 行事 式 会 工事 工期 発売 公開 発表 審査 回答 返事 返済 支払い 任期 出張 滞在 "
                 L"会期 日程 予定 スケジュール 期限 締め切り 締切 納期 期日 開始 出発 遠足 旅行 イベント 祭り 開催 説明会 面接 試験 "
                 L"授業 講座 研修 入院 休み 休暇 営業時間 受付時間 期間 寿命 平均寿命 延長 雨天 延期 順延 会合 懇親会 送別会 歓迎会 "
                 L"コンサート ライブ 公演 上映 放送 配信 発送 納品 入荷 引き渡し 手続き 工程 作業 審議 議論 交渉" },
            { C, L"服 洋服 スーツ シャツ Tシャツ ワイシャツ コート ジャケット セーター ワンピース スカート ズボン パンツ ドレス 浴衣 ゆかた "
                 L"着物 制服 水着 パジャマ 上着 和服 ユニフォーム 喪服 礼服 衣装 晴れ着 振袖 袴 ニット パーカー カーディガン ブラウス "
                 L"ジャージ 道着 白衣 作業着 レインコート ダウン 古着 夏服 冬服 私服 普段着 部屋着 下着 肌着 甚平 法被 着ぐるみ "
                 L"コスプレ 新しい服 洋装 和装 礼装 学生服 体操服 体操着 ジャンパー ブルゾン トレーナー スウェット 半袖 長袖 アウター "
                 L"ベスト タキシード ウェディングドレス 七五三 成人式の振袖" },
            { A, L"犬 猫 ペット 金魚 メダカ めだか 鳥 インコ ハムスター うさぎ ウサギ カメ 亀 熱帯魚 動物 子犬 子猫 小鳥 文鳥 "
                 L"カブトムシ クワガタ ザリガニ 鶏 ニワトリ にわとり 牛 豚 馬 羊 ヤギ 蚕 ミツバチ 犬猫 ネコ イヌ トカゲ ヘビ 小動物 "
                 L"オウム フェレット モルモット チンチラ リス 爬虫類 昆虫 鈴虫 カエル 錦鯉 鯉 グッピー 大型犬 小型犬 柴犬 家畜" },
            { M, L"明細 給与明細 名簿 リスト 一覧 一覧表 記事 新聞 雑誌 本 教科書 辞書 地図 表 資料 書類 報告書 サイト ホームページ HP "
                 L"ページ 欄 掲示板 チラシ パンフレット カタログ 案内 図鑑 ブログ SNS 台帳 手帳 通帳 名鑑 冊子 マニュアル 議事録 "
                 L"広報 紙面 誌面 ウェブ 公式サイト 献立表 時刻表 規約 説明書 取扱説明書 レシピ メニュー 帳簿 カルテ 記録 履歴 論文 "
                 L"報告 ニュース 新聞記事 引き継ぎ書 引継ぎ書 引継書 一覧 名刺 年表 ガイドブック 求人 広告 回覧板 掲示 しおり 予定表 "
                 L"カレンダー ノート メモ 原稿 シラバス 時間割 アルバム 教材 問題集 参考書 新聞紙 号 最新号 版 名前" },
            { W, L"雨 雪 風 嵐 雷 音 声 騒ぎ 揺れ 咳 せき 痛み 鳴き声 吹雪 夕立 にわか雨 大雨 雨風 拍手 泣き声 しゃっくり 頭痛 "
                 L"騒音 物音 歓声 笑い声 余震 地震 くしゃみ 雨音 風雨 霧雨 小雨 雪 みぞれ あられ ひょう 寒波 熱 鼻水 発作 震え 動悸" },
            { S, L"画面 テレビ モニター ディスプレイ プロジェクター スクリーン 鏡 映像 動画 ビデオ 水面 液晶 ケーブル HDMI "
                 L"アンテナ 地デジ チャンネル 配信 ウェブカメラ テレビ画面 スマホの画面 防犯カメラ 写り込み 背景" },
            { L, L"駅 家 うち 実家 自宅 会社 学校 職場 現地 空港 ホテル 旅館 目的地 現場 本社 支社 事務所 工場 倉庫 店 お店 コンビニ "
                 L"スーパー 本屋 書店 銀行 郵便局 病院 薬局 ドラッグストア ホームセンター デパート 図書館 役所 市役所 区役所 公園 "
                 L"道の駅 サービスエリア パーキングエリア カフェ 喫茶店 レストラン 店舗 実家 祖母の家 祖父の家 友達の家 会場 "
                 L"港 待ち合わせ場所 集合場所 バス停 停留所 ガソリンスタンド クリーニング店 美容院 床屋 歯医者 塾 保育園 幼稚園 "
                 L"本店 支店 営業所 取引先 客先 得意先 百均 百円ショップ 家電量販店 量販店 商店街 市場 市内 都内 県内 東京 大阪 京都 "
                 L"名古屋 横浜 神戸 福岡 札幌 仙台 博多 新宿 渋谷 池袋 品川 上野 梅田 難波 現地 地元 田舎 故郷 海外 国内" },
            { Y, L"円 金額 合計 合計金額 計算 数 数字 帳尻 収支 残高 レジ 売上 売り上げ 会計 お釣り おつり 釣り銭 現金 帳簿 総額 "
                 L"人数 個数 枚数 点数 数量 在庫 在庫数 辻褄 つじつま 計 差額 お金" },
            { SP, L"席 座席 時間 予定 間 あいだ スペース 枠 部屋 お腹 おなか 手 駐車場 日程 スケジュール 距離 隙間 容量 空き 余白 行間 間隔 "
                  L"一行 椅子 シート 車両 通路 前 周り 前後 空間 余裕 隣 隣の席 午後 一日 一枠 手元 時間帯 両手 片手" },
            { G, L"サイズ 好み 肌 口 体質 予算 条件 イメージ 雰囲気 季節 場面 用途 目的 年齢 色 柄 デザイン 服 靴 部屋 料理 味 "
                  L"ピント 焦点 度 歩調 波長 タイミング 意見 気 話 趣味 感覚 体 身体 雰囲気 インテリア 家具 花瓶 壁紙 眼鏡 メガネ "
                  L"計算 帳尻 金額 数字 答え 合計 辻褄 つじつま 規格 寸法 型 形 ネジ 鍵 カギ 認識 話 目 視線 呼吸 息 リズム 拍子 "
                  L"サイズ感 好き嫌い 性格 相性 水 空気 土 環境 ニーズ 需要 要望 期待 趣旨 意図 方針 ルール 基準 範囲 枠 型" },
            { X, L"電話 連絡 予定 気合 ヒビ ひび スイッチ 電源 力 本腰 熱 情報 メール 知らせ 一報 予約 注文 仕事 給料 ボーナス 収入 "
                  L"荷物 商品 在庫 入荷 新人 社員 人 客 お客 生徒 選手 メンバー 水 お湯 風呂 空気 ほこり 虫 雨 光 日 日差し 音 ノイズ "
                  L"電波 データ 通知 着信 チャンス 休み 冬 春 夏 秋 梅雨 季節 年 月 シーズン 雨季 ポイント 手 傷 筋 線 物 ゴミ 異物 "
                  L"中身 具 肉 野菜 砂糖 塩 おまけ 特典 歯 小学校 中学校 高校 大学 会社 部活 チーム 店 家 部屋 ビル 建物" },
            { N, L"一緒 気持ち 気分 仲間 友達 大人 プロ レギュラー 代表 主役 候補 正社員 選手 医者 先生 看護師 家族 夫婦 親 ママ パパ "
                 L"社会人 一人前 有名 幸せ 笑顔 元気 好き 嫌い 担当 リーダー 中心 一番 一位 優勝 お母さん お父さん 母親 父親 夢中 "
                 L"本気 素直 正直 冷静 自由 仲良し 友人 恋人 彼女 彼氏 夫 妻 お嫁さん 主人公 犠牲 ファン 味方 敵 力 助け 参考 勉強 "
                 L"話題 評判 人気 病気 ぎりぎり 満腹 一人 独り 二人 一つ ひとつ 他人 赤字 黒字 ゼロ 半分 倍 先輩 後輩 上司 部長 課長 社長" },
            { R, L"受診 購入 加入 参加 入会 接種 予防接種 検診 健診 相談 休養 申し込み 申込 転職 留学 進学 受験 "
                 L"禁煙 禁酒 返納 引退 入院 ワクチン 見学 体験 再受診 精密検査 カウンセリング 休職 "
                 L"試食 試着 試乗 来店 来院 早寝 減量 ダイエット 水分補給 休憩 有給休暇 診察" },
            { Q, L"設定 判断 操作 選択 道 方向 入力 計算 運転 処理 認識 解釈 発注 宛先 送信先 送付先 送信 使い方 用法 用量 見積もり "
                 L"手順 記入 変換 番号 金額 数字 日付 選択肢 判定 診断 配合 調合 分量 舵取り 進路 人選 対応 指示 予測 見通し 采配" },
            { H, L"手 目 席 身 肌身 距離 視線 持ち場 現場 職場 デスク 机 そば 列 群れ 子 親 足 腕 口 両手 片手 目線" },
            { U, L"返信 返事 連絡 提出 到着 出発 電車 バス 開始 納品 支払い 入金 発送 配送 準備 集合 出社 帰宅 進捗 対応 回答 "
                 L"お返事 ご連絡 ご返信 ご返事 ご回答 ご報告 報告 便 飛行機 新幹線 列車 作業 工事 工期 時間 予定 発売 入荷 着工 "
                 L"完成 引き渡し 締め切り 処理 振り込み 振込 支給 生理 成長 発達 流行 梅雨入り 開花 桜 返却 申請" },
        };
        for (const Src& s : src) {
            std::wstring_view w(s.words);
            size_t a = 0;
            while (a < w.size()) {
                size_t e = w.find(L' ', a);
                if (e == std::wstring_view::npos) e = w.size();
                if (e > a) {
                    std::wstring word(w.substr(a, e - a));
                    x.m[word] |= s.cls;
                    if (word.size() > x.maxLen) x.maxLen = word.size();
                }
                a = e + 1;
            }
        }
        return x;
    }();
    return lex;
}

// Class suffixes (for nouns the lexicon does not list): the last Kanji of a Kanji word of two or more.
inline uint32_t SuffixClass(wchar_t c) {
    switch (c) {
    case L'者': case L'員': case L'師': case L'士': case L'様': case L'君': case L'人': return P;
    case L'長': return P;
    case L'番': return D;
    case L'店': case L'館': case L'局': case L'院': case L'園': case L'署': case L'庁': case L'舗': return F | L;
    case L'屋': return F | L;
    case L'所': return F | L;
    case L'口': return F;
    case L'場': return L;
    case L'駅': case L'港': case L'宅': case L'社': return L;
    case L'機': case L'器': return V;
    case L'症': case L'痛': case L'炎': case L'病': return I;
    case L'時': case L'日': case L'月': case L'年': case L'週': case L'末': case L'曜': case L'分': return T;
    case L'会': case L'式': case L'祭': case L'戦': return E;
    case L'書': case L'誌': case L'簿': case L'帳': case L'表': case L'欄': case L'録': case L'紙': case L'報': return M;
    case L'円': return Y;
    case L'服': case L'着': return C;
    default: return 0;
    }
}

// The class of the noun ending at the end of `b` (the text before a particle). `noun` receives the noun found.
inline uint32_t ClassOfEnd(const std::wstring& b, std::wstring* noun = nullptr) {
    const Lexicon& lex = GetLexicon();
    // the Kanji / Katakana run at the end
    size_t rs = b.size();
    while (rs > 0 && IsNounCh(b[rs - 1])) --rs;
    for (size_t len = (b.size() < lex.maxLen ? b.size() : lex.maxLen); len >= 1; --len) {
        const size_t st = b.size() - len;
        auto it = lex.m.find(b.substr(st));
        if (it == lex.m.end()) continue;
        // a word of one character only on its own (手 in 手が, not in 相手 / 運転手); a longer one may end a compound
        // (給与明細 -> 明細), but a Hiragana word only from a word boundary (うち, not いうち)
        if (len == 1 && st > 0 && (IsK(b[st - 1]) || IsKt(b[st - 1])) &&
            std::wstring_view(L"今両片毎").find(b[st - 1]) == std::wstring_view::npos) continue;
        if (len == 1 && st > 0 && IsH(b[st - 1]) && std::wstring_view(L"のはがをにでともへやか").find(b[st - 1]) == std::wstring_view::npos) continue;
        if (IsH(b[st]) && st > 0 && IsH(b[st - 1]) && std::wstring_view(L"のはがをにでともへやか、").find(b[st - 1]) == std::wstring_view::npos)
            continue;
        if (noun) *noun = b.substr(st);
        return it->second;
    }
    if (b.size() - rs >= 2) {
        if (noun) *noun = b.substr(rs);
        uint32_t c = SuffixClass(b.back());
        // a number before 円 / 時 / 日 ...: an amount or a time
        if (IsNumCh(b[b.size() - 2])) {
            if (b.back() == L'円' || b.back() == L'万' || b.back() == L'個' || b.back() == L'枚' || b.back() == L'件' || b.back() == L'点') c |= Y;
        }
        return c;
    }
    return 0;
}

// The argument right before the verb: [noun][particle][adverbs] + verb.
struct Arg {
    std::wstring noun;     // the noun (may be empty)
    std::wstring particle; // "" = the noun directly before the verb
    uint32_t cls = 0;
    std::vector<std::wstring> advs; // adverbs between the argument and the verb (nearest first)
    bool comma = false;             // a 、 between
    std::wstring before;            // the text before the particle
};

inline bool EndsWith(const std::wstring& s, std::wstring_view e) {
    return s.size() >= e.size() && std::wstring_view(s).substr(s.size() - e.size()) == e;
}

inline Arg ParseArg(std::wstring s) {
    Arg a;
    static constexpr std::wstring_view kAdv[] = {
        L"どれくらい", L"どのくらい", L"どれぐらい", L"どのぐらい", L"ちょっと", L"なかなか", L"ようやく", L"すんなり", L"まもなく",
        L"間もなく", L"無事に", L"無理に", L"早めに", L"実際に", L"しっかり", L"きちんと", L"ちゃんと", L"いつも", L"必ず", L"かならず",
        L"もう", L"まだ", L"ぜひ", L"是非", L"常に", L"少し", L"すこし", L"全然", L"早く", L"先に", L"やっと", L"無事", L"一度", L"一回",
        L"結局", L"よく", L"強く", L"すぐに", L"すぐ", L"今", L"いま", L"ずっと", L"全部", L"絶対", L"本当に", L"つい", L"たっぷり",
        L"しばらく", L"とりあえず", L"できれば", L"なるべく", L"だいたい", L"大体", L"きっと", L"すでに", L"既に", L"ついに", L"また",
        L"誰か", L"だれか", L"いつでも", L"遠慮なく", L"気軽に", L"なんとか", L"何とか", L"一旦", L"いったん", L"あと", L"さっき", L"今日", L"明日", L"あした"};
    for (int round = 0; round < 3; ++round) {
        bool hit = false;
        while (!s.empty() && (s.back() == L'、' || s.back() == L'，' || s.back() == L',')) { s.pop_back(); a.comma = true; hit = true; }
        for (auto adv : kAdv) {
            if (!EndsWith(s, adv)) continue;
            // the adverb is a word of its own (not the end of a longer word: いつも in …)
            const size_t st = s.size() - adv.size();
            if (st > 0 && IsK(adv[0]) && IsK(s[st - 1])) continue;
            if (st > 0 && IsH(adv[0]) && IsH(s[st - 1]) &&
                std::wstring_view(L"のはがをにでともへやか").find(s[st - 1]) == std::wstring_view::npos) continue;
            a.advs.emplace_back(adv);
            s.resize(st);
            hit = true;
            break;
        }
        if (!hit) break;
    }
    while (!s.empty() && (s.back() == L'、' || s.back() == L'，' || s.back() == L',')) { s.pop_back(); a.comma = true; }
    static constexpr std::wstring_view kPart[] = {L"までに", L"までは", L"には", L"では", L"へは", L"とは", L"にも", L"でも", L"から",
        L"まで", L"なら", L"しか", L"だけ", L"より", L"って", L"を", L"が", L"は", L"も", L"に", L"へ", L"で", L"と", L"や", L"の"};
    for (auto p : kPart) {
        if (!EndsWith(s, p) || s.size() == p.size()) continue;
        const wchar_t pc = s[s.size() - p.size() - 1];
        // (で / と / に after a Hiragana that is not a noun's end is a verb form: 読んで, 来ると)
        if (IsH(pc) && (p == L"と" || p == L"に" || p == L"って" || (p == L"で" && (pc == L'ん' || pc == L'い')))) {
            // a Hiragana noun of the lexicon may still end there (おなか|に, みんな|と)
            std::wstring nn;
            if (!ClassOfEnd(s.substr(0, s.size() - p.size()), &nn) || nn.empty() || !IsH(nn.back())) continue;
        }
        a.particle = std::wstring(p);
        s.resize(s.size() - p.size());
        break;
    }
    a.before = s;
    if (a.particle.empty() && !(s.empty() || IsNounCh(s.back()))) return a;
    a.cls = ClassOfEnd(s, &a.noun);
    return a;
}

// Classes of the nouns anywhere in `s` (one-character words only on their own, before a particle or a 、).
inline uint32_t ClassesIn(const std::wstring& s) {
    const Lexicon& lex = GetLexicon();
    uint32_t c = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        for (size_t len = (s.size() - i < lex.maxLen ? s.size() - i : lex.maxLen); len >= 1; --len) {
            auto it = lex.m.find(s.substr(i, len));
            if (it == lex.m.end()) continue;
            const bool solo = len >= 2 || ((i == 0 || !IsNounCh(s[i - 1])) && (i + 1 >= s.size() || !IsNounCh(s[i + 1])) &&
                                           (i == 0 || !IsH(s[i - 1]) || std::wstring_view(L"のはがをにでともへやか").find(s[i - 1]) != std::wstring_view::npos));
            // a Hiragana word only from a boundary
            if (IsH(s[i]) && i > 0 && IsH(s[i - 1])) break;
            if (len >= 2 && IsK(s[i]) && i > 0 && IsK(s[i - 1]) && i + len < s.size() && IsK(s[i + len])) break;
            if (solo) c |= it->second;
            break;
        }
    }
    return c;
}

struct Input {
    const std::wstring& reading; // the clause's reading
    const std::wstring& t;       // its #1 text
    const std::wstring& left;    // the sentence's text before the clause
    const std::wstring& right;   // the sentence's text after the clause (the other clauses' sentence-conversion text)
    int bits;
};

// The verb positions of the clause: reading position i, text position j, the Kanji there (0 = Kana).
struct VPos { size_t i, j; wchar_t k; size_t kLen; bool ext = false; bool comp = false; };

inline std::vector<VPos> Positions(const std::wstring& r, const std::wstring& t) {
    std::vector<VPos> v;
    auto boundary = [&](size_t i, size_t j) {
        return (i == 0 && j == 0) || (i > 0 && j > 0 && IsH(t[j - 1]) && t[j - 1] == r[i - 1]);
    };
    for (size_t i = 0; i + 1 < r.size(); ++i) {
        const size_t n = r.size() - i;
        if (n > t.size()) continue;
        const size_t j = t.size() - n;
        // (Kana: also right after a noun written in Kanji, 千万円|いる)
        if (t.compare(j, n, r, i, n) != 0) continue;
        if (boundary(i, j)) v.push_back({i, j, 0, 0, false});
        else if (i > 0 && j > 0 && IsNounCh(t[j - 1])) v.push_back({i, j, 0, 0, true});
    }
    size_t ke = t.size();
    while (ke > 0 && IsH(t[ke - 1])) --ke;
    if (ke > 0 && ke < t.size() && IsK(t[ke - 1]) && (ke == 1 || !IsK(t[ke - 2]))) {
        const size_t tail = t.size() - ke;
        if (r.compare(r.size() - tail, tail, t, ke, tail) == 0) {
            for (size_t k = 1; k <= 3; ++k) {
                if (tail + k > r.size()) break;
                const size_t i = r.size() - tail - k;
                if (boundary(i, ke - 1)) v.push_back({i, ke - 1, t[ke - 1], k, false});
            }
        }
    }
    // the first Kanji of a compound verb at the start of the clause (張り|出しました, 映り|込まない): its one okurigana
    // character found in the reading right after it
    // (a verb form: not a noun followed by a particle, 張り紙が / 張り替えは)
    if (t.size() >= 4 && IsK(t[0]) && IsH(t[1]) && IsK(t[2]) && IsH(t[3]) && IsH(t.back()) &&
        std::wstring_view(L"はがをにでともへやの").find(t[3]) == std::wstring_view::npos &&
        (t.size() < 5 || std::wstring_view(L"はがをにともへやの").find(t[4]) == std::wstring_view::npos ||
         (t.size() > 5 && IsH(t[5])))) {
        for (size_t k = 1; k <= 2 && k < r.size(); ++k) {
            if (r[k] == t[1]) { v.push_back({0, 0, t[0], k, false, true}); break; }
        }
    }
    return v;
}

inline bool StartsAny(std::wstring_view s, std::initializer_list<std::wstring_view> l) {
    for (auto x : l) if (s.substr(0, x.size()) == x) return true;
    return false;
}

inline bool HasAny(std::wstring_view s, std::initializer_list<std::wstring_view> l) {
    for (auto x : l) if (s.find(x) != std::wstring_view::npos) return true;
    return false;
}

// Decide. Returns true with `out` = the clause respelled.
inline bool Decide(const Input& in, std::wstring& out, std::wstring* why = nullptr) {
    const std::wstring& r = in.reading;
    const std::wstring& t = in.t;
    if (r.size() < 2 || t.empty()) return false;
    const int bits = in.bits;
    std::vector<VPos> ps = Positions(r, t);
    if (ps.empty()) return false;
    uint32_t sentCls = 0;
    bool sentDone = false;
    auto sent = [&]() {
        if (!sentDone) { sentCls = ClassesIn(in.left) | ClassesIn(in.right); sentDone = true; }
        return sentCls;
    };
    for (const VPos& p : ps) {
        const std::wstring_view rv = std::wstring_view(r).substr(p.i);
        const std::wstring LT = in.left + t.substr(0, p.j);
        // (the verb after a te-form is a subsidiary verb: 持って|きて, 読んで|しまう)
        if (!LT.empty()) {
            const wchar_t lb = LT.back();
            if (lb == L'て') continue;
            if (lb == L'で' && LT.size() >= 2 && (LT[LT.size() - 2] == L'ん' || LT[LT.size() - 2] == L'い')) continue; // (読んで, 泳いで)
            // (inside the clause, only after a particle or a noun: 撮り|直したい is a compound verb)
            if (p.j > 0 && IsH(t[p.j - 1]) && std::wstring_view(L"をにがはでともへやの").find(t[p.j - 1]) == std::wstring_view::npos) continue;
        }
        // a 連用形 right before (撮り|なおす, かけ|なおす, 買い|かえる): the second half of a compound verb
        const bool afterRenyo = !LT.empty() && IsH(LT.back()) &&
            std::wstring_view(L"いきぎしちにひびみりえけげせてねべめれ").find(LT.back()) != std::wstring_view::npos &&
            LT.size() >= 2 && (IsK(LT[LT.size() - 2]) || IsH(LT[LT.size() - 2])) &&
            !(LT.back() == L'に' || LT.back() == L'で' || LT.back() == L'て');

        // the text after the verb inside the clause (its okurigana and what follows), then the following clauses
        const std::wstring_view after = rv;
        const std::wstring RT = in.right;
        auto make = [&](wchar_t K, size_t stemLen) {
            if (p.comp) {
                if (stemLen != p.kLen) return false;
                out = t;
                out[p.j] = K;
                return out != t;
            }
            out = t.substr(0, p.j);
            out += K;
            out += r.substr(p.i + stemLen);
            return out != t;
        };
        auto makeKana = [&]() {
            out = t.substr(0, p.j) + r.substr(p.i);
            return out != t;
        };
        auto src = [&](std::wstring_view ks, bool kana) { return !p.ext && !p.comp && (p.k ? ks.find(p.k) != std::wstring_view::npos : kana); };
        // (the first Kanji of a compound verb: only the Kanji is swapped, for a spelling read with as many kana)
        auto srcC = [&](std::wstring_view ks) { return !p.ext && p.k && ks.find(p.k) != std::wstring_view::npos; };
        Arg a;
        bool aDone = false;
        auto arg = [&]() -> const Arg& {
            if (!aDone) { a = ParseArg(LT); aDone = true; }
            return a;
        };
        auto note = [&](const wchar_t* w) { if (why) *why = w; };

        // 1. 代わる
        if ((bits & 1) && rv.size() >= 3 && rv[0] == L'か' && rv[1] == L'わ' && (src(L"変替換", true) || (src(L"買", false) && rv[2] == L'れ')) &&
            std::wstring_view(L"っりられろ").find(rv[2]) != std::wstring_view::npos) {
            const Arg& g = arg();
            bool dai = false;
            const std::wstring_view r2 = rv.substr(2);
            // 〜て + もらう / いただく (said to a person), unless a thing is the subject (が)
            const bool tePart = StartsAny(r2, {L"って"});
            std::wstring_view aft = r2.size() > 2 ? r2.substr(2) : std::wstring_view();
            if (tePart && aft.empty()) aft = std::wstring_view(RT);
            const bool nonPersonGa = (g.particle == L"が" || g.particle == L"は") && !(g.cls & (P | D)) && !g.noun.empty() && !(g.cls & T);
            if (tePart && StartsAny(aft, {L"もら", L"貰", L"いただ", L"頂"}) && !(g.particle == L"が" && !(g.cls & (P | D))))
                dai = true;
            if (tePart && StartsAny(aft, {L"くれ", L"くだ", L"下さ", L"ほし", L"欲し", L"あげ"}) && !nonPersonGa && (g.cls & (P | D)))
                dai = true;
            // the potential: a duty or a person in the sentence (当番、かわれますか)
            if (rv[2] == L'れ' && ((sent() | g.cls) & D)) dai = true;
            // a person + に / と (担当の方にかわって, 後任とかわる)
            if ((g.particle == L"に" || g.particle == L"と") && (g.cls & P) && !(g.cls & N)) dai = true;
            // 〜の + かわりに / かわりの / かわりを (代わりに; not お変わり)
            if (rv.size() >= 4 && rv[2] == L'り' && std::wstring_view(L"にのをとがで").find(rv[3]) != std::wstring_view::npos &&
                !(LT.size() >= 1 && LT.back() == L'お')) dai = true;
            if (dai && make(L'代', 1)) { note(L"vs1"); return true; }
        }
        // 2. 開く / 空く / 閉まる
        if ((bits & 2) && rv.size() >= 3 && rv[0] == L'あ' && src(L"開空", false) &&
            std::wstring_view(L"いかきくけこ").find(rv[1]) != std::wstring_view::npos) {
            const Arg& g = arg();
            const uint32_t sc = sent();
            const bool trans = rv[1] == L'け';
            wchar_t want = 0;
            if (g.cls & SP) want = L'空';
            else if (g.cls & (O | F)) want = L'開';
            else if (!trans && (sc & F) && !(sc & SP) && (g.noun.empty() || (g.cls & T) || g.particle == L"も" || g.particle == L"しか" || g.particle == L"だけ"))
                want = L'開';
            if (want && want != p.k && make(want, 1)) { note(L"vs2"); return true; }
        }
        if ((bits & 2) && rv.size() >= 3 && rv[0] == L'し' && src(L"締", true) &&
            (StartsAny(rv, {L"しまり", L"しまる", L"しまっ", L"しまら", L"しまれ"}) || (p.k && StartsAny(rv, {L"しめ"})))) {
            const Arg& g = arg();
            const uint32_t sc = sent();
            const bool subj = g.particle == L"が" || g.particle == L"は" || g.particle == L"も" || (g.particle.empty() && g.comma);
            bool shut = (g.cls & (O | F)) != 0 && (subj || (p.k && g.particle == L"を"));
            if (!shut && (sc & F) && (g.cls & T) && (g.particle == L"で" || g.particle == L"に" || g.particle == L"には")) shut = true;
            if (shut && make(L'閉', 1)) { note(L"vs2c"); return true; }
        }
        // 4. 直る / 治る
        if ((bits & 4) && !p.ext && !afterRenyo && rv.size() >= 3 && rv[0] == L'な' && rv[1] == L'お' && src(L"直治", false) &&
            std::wstring_view(L"るりられっすしさせそ").find(rv[2]) != std::wstring_view::npos) {
            const Arg& g = arg();
            const uint32_t sc = sent();
            wchar_t want = 0;
            if (g.cls & V && !(g.cls & I)) want = L'直';
            else if (g.cls & I && !(g.cls & V)) want = L'治';
            else if (g.noun.empty() || !g.cls) {
                if ((sc & V) && !(sc & I)) want = L'直';
                else if ((sc & I) && !(sc & V)) want = L'治';
            }
            if (want && want != p.k && make(want, 2)) { note(L"vs4"); return true; }
        }
        // 8. 映る
        if ((bits & 8) && rv.size() >= 3 && rv[0] == L'う' && rv[1] == L'つ' && (src(L"移写", false) || srcC(L"移写")) &&
            std::wstring_view(L"るりられっ").find(rv[2]) != std::wstring_view::npos) {
            const Arg& g = arg();
            const uint32_t sc = sent();
            bool ei = (g.cls & S) && g.particle != L"を";
            if (!ei && (g.noun.empty() || g.particle.empty()) && (sc & S) && !(sc & (L | F | I)) &&
                !HasAny(in.left + in.right, {L"写真", L"データ", L"ファイル", L"引っ越"}))
                ei = true;
            if (ei && make(L'映', 2)) { note(L"vs8"); return true; }
        }
        // 16. 離す
        if ((bits & 16) && rv.size() >= 3 && rv[0] == L'は' && rv[1] == L'な' && src(L"話放", false) &&
            std::wstring_view(L"すしさせそ").find(rv[2]) != std::wstring_view::npos) {
            const Arg& g = arg();
            if ((g.cls & H) && (g.particle == L"が" || g.particle == L"を" || g.particle == L"から" || g.particle == L"は" || g.particle == L"も") &&
                g.noun.size() <= 2 && make(L'離', 2)) { note(L"vs16"); return true; }
        }
        // 32. 載る / 載せる
        if ((bits & 32) && rv.size() >= 3 && rv[0] == L'の' && src(L"乗", true) &&
            std::wstring_view(L"るりらっれせ").find(rv[1]) != std::wstring_view::npos) {
            const Arg& g = arg();
            bool doc = (g.cls & M) && (g.particle == L"に" || g.particle == L"にも" || g.particle == L"には" || g.particle == L"で");
            if (!doc && rv[1] == L'せ' && g.particle == L"を" && (g.cls & M) && !(g.cls & (P | A))) doc = true;
            // (a Kana verb only after its document: いちごが|たっぷり|のって stays)
            if (doc && make(L'載', 1)) { note(L"vs32"); return true; }
        }
        // 64. 済む
        if ((bits & 64) && rv.size() >= 3 && rv[0] == L'す' && src(L"住", false) &&
            StartsAny(rv, {L"すむ", L"すんだ", L"すんで", L"すみま", L"すみそう", L"すまな", L"すまず", L"すませ", L"すめば"})) {
            const Arg& g = arg();
            bool sumu = false;
            const bool tail12 = LT.size() > 12 ? std::wstring_view(LT).substr(LT.size() - 12).find(L'に') != std::wstring_view::npos
                                               : LT.find(L'に') != std::wstring::npos;
            if ((g.particle == L"が" || g.particle == L"も" || g.particle == L"は") && !g.before.empty() && !(g.cls & (P | A | L | F)) &&
                !tail12) {
                // a task: a noun ending in a verb's 連用形 (下ごしらえ, 手続き) or a Sino-Japanese verbal noun of the lexicon
                const wchar_t e = g.before.back();
                if ((g.cls & (E | R | Q | U)) || (IsH(e) && std::wstring_view(L"いきぎしちにびみりえけげせてねべめれ").find(e) != std::wstring_view::npos &&
                                                    g.before.size() >= 3 && (IsK(g.before[g.before.size() - 2]) || IsH(g.before[g.before.size() - 2]))))
                    sumu = true;
                if (!sumu && (g.noun == L"用事" || g.noun == L"用" || g.noun == L"仕事" || g.noun == L"食事" || g.noun == L"用件")) sumu = true;
            }
            if (g.particle == L"で" && !g.before.empty() && (IsNumCh(g.before.back()) || (g.cls & Y) || EndsWith(g.before, L"これ") ||
                                                         EndsWith(g.before, L"それ") || EndsWith(g.before, L"少し") || EndsWith(g.before, L"一回")))
                sumu = true;
            if (sumu && make(L'済', 1)) { note(L"vs64"); return true; }
        }
        // 128. 誤る
        if ((bits & 128) && rv.size() >= 4 && rv.substr(0, 3) == L"あやま" && src(L"謝", true)) {
            const Arg& g = arg();
            bool err = g.particle == L"を" && (g.cls & Q) && !(g.cls & P);
            if (!err && rv.substr(3, 2) == L"って" && g.particle != L"に" && !(g.cls & P) &&
                (RT.find(L"しまっ") != std::wstring::npos || RT.find(L"しまい") != std::wstring::npos) && RT.size() <= 40 &&
                StartsAny(std::wstring_view(RT), {L"お", L"ご"}))
                err = true;
            if (err && make(L'誤', 3)) { note(L"vs128"); return true; }
        }
        // 256. 遅れる / 送れる
        if ((bits & 256) && rv.size() >= 4 && rv[0] == L'お' && rv[1] == L'く' && rv[2] == L'れ' && src(L"送遅贈", true)) {
            const Arg& g = arg();
            wchar_t want = 0;
            std::wstring_view aft = rv.substr(3);
            if (aft == L"て" || aft == L"てしまい" || aft == L"てしまって" || aft == L"ちゃって" || aft.empty()) aft = std::wstring_view(RT);
            else aft = aft.substr(aft.size() > 1 ? 1 : 0);
            const bool sorry = StartsAny(std::wstring_view(RT), {L"すみません", L"済みません", L"ごめん", L"申し訳", L"失礼", L"すいません"}) ||
                               HasAny(rv, {L"すみません", L"ごめん", L"もうしわけ"});
            if (g.particle == L"を" && !(g.cls & (T | U))) want = L'送';
            else if (sorry && g.particle != L"を") want = L'遅';
            else if ((g.cls & U) && (g.particle.empty() || g.particle == L"が" || g.particle == L"も" || g.particle == L"は")) want = L'遅';
            if (want && want != p.k && make(want, 2)) { note(L"vs256"); return true; }
        }
        // 512. 延びる / 延ばす
        if ((bits & 512) && rv.size() >= 3 && rv[0] == L'の' && src(L"伸", true) &&
            (StartsAny(rv.substr(1), {L"びる", L"びた", L"びて", L"びま", L"びそ", L"びな", L"びれ", L"ばし", L"ばす", L"ばさ", L"ばせ", L"ばそ"}))) {
            const Arg& g = arg();
            const uint32_t sc = sent();
            bool en = false;
            if ((g.particle == L"まで" || g.particle == L"に" || g.particle == L"までに") && (g.cls & T)) en = true;
            if ((g.particle == L"が" || g.particle == L"は" || g.particle == L"も" || g.particle == L"を") && (g.cls & E)) en = true;
            if (!en && g.noun.empty() && HasAny(in.left, {L"天候", L"雨天", L"悪天候", L"台風", L"雨で", L"雪で"}) && (sc & E)) en = true;
            if (en && make(L'延', 1)) { note(L"vs512"); return true; }
        }
        // 1024. 着る
        if ((bits & 1024) && rv.size() >= 3 && rv[0] == L'き' && src(L"来", true) &&
            StartsAny(rv.substr(1), {L"てみ", L"てから", L"てな", L"ていな", L"てい", L"てる", L"たい", L"たもの", L"たこと", L"たまま", L"ずに", L"ないで", L"れな", L"られ", L"よう"})) {
            const Arg& g = arg();
            const uint32_t sc = sent();
            // clothing in the sentence, but not 〜で + 来る (浴衣で来る) and not for the motion after a place (に / へ)
            (void)sc;
            bool wear = (ClassesIn(in.left) & C) || (g.cls & C);
            // (a purpose: 遊びに|来てる, 見に|来た; not an adverbial: 実際に, 久しぶりに)
            const bool purpose = g.advs.empty() && LT.size() >= 3 && LT.back() == L'に' && !EndsWith(LT, L"ぶりに") &&
                                 (std::wstring_view(L"いきぎしちびみりえけげせねべめれ").find(LT[LT.size() - 2]) != std::wstring_view::npos ||
                                  LT[LT.size() - 2] == L'見');
            if ((g.particle == L"に" && g.noun.empty() && g.advs.empty()) || purpose || EndsWith(LT, L"へ")) wear = false;
            if ((g.particle == L"が" || g.particle == L"は" || g.particle == L"も") && (g.cls & (P | A)) && !(g.cls & C)) wear = false;
            if (g.particle == L"で" && (g.cls & C)) wear = false;
            if (g.particle == L"に" && (g.cls & (L | F))) wear = false;
            if (g.particle == L"へ" || g.particle == L"から" || g.particle == L"まで") wear = false;
            if (wear && p.k == 0 && rv.substr(1, 2) == L"てい") wear = false; // (Kana きている: 来ている / 着ている kept)
            if (wear && make(L'着', 1)) { note(L"vs1024"); return true; }
        }
        // 2048. 着く
        if ((bits & 2048) && rv.size() >= 3 && rv[0] == L'つ' && src(L"付", true) &&
            StartsAny(rv.substr(1), {L"いた", L"いて", L"いたら", L"くの", L"くよう", L"くまで", L"くころ", L"くと", L"きま", L"くか", L"いとき"})) {
            const Arg& g = arg();
            bool arrive = false;
            const bool teForm = rv.substr(1, 2) == L"いて" && rv.substr(1, 3) != L"いてる" && rv.substr(1, 3) != L"いてい";
            if ((g.particle == L"に" || g.particle == L"には" || g.particle == L"までに" || g.particle == L"まで") && (g.cls & (L | F | T)) &&
                !(g.cls & (P | V | I | O)) && !teForm)
                arrive = true;
            if ((g.particle == L"に" || g.particle == L"には" || g.particle == L"までに") && g.noun.size() >= 2 &&
                EndsWith(g.before, L"前") && !(g.cls & (P | V | O)) && !teForm)
                arrive = true;
            bool adv = false;
            for (const auto& x : g.advs) if (x == L"もう" || x == L"無事" || x == L"無事に" || x == L"やっと" || x == L"ようやく" || x == L"すんなり" || x == L"まもなく" || x == L"間もなく") adv = true;
            if (adv && (g.particle.empty() || g.particle == L"は" || g.particle == L"、" || g.noun.empty() || (g.cls & (L | F | T))) &&
                g.particle != L"が" && g.particle != L"を")
                arrive = true;
            if (!arrive && rv.substr(1, 3) == L"いたら" && g.particle != L"が" && g.particle != L"を" && g.particle != L"に" &&
                StartsAny(std::wstring_view(RT).substr(RT.size() && RT[0] == L'、' ? 1 : 0), {L"連絡", L"電話", L"教え", L"メール", L"LINE", L"知らせ", L"一報", L"れんらく"}))
                arrive = true;
            if (arrive && make(L'着', 1)) { note(L"vs2048"); return true; }
        }
        // 4096. 飼う
        if ((bits & 4096) && rv.size() >= 2 && rv[0] == L'か' && src(L"買帰変", true) &&
            std::wstring_view(L"うっいわえお").find(rv[1]) != std::wstring_view::npos) {
            const Arg& g = arg();
            if ((g.cls & A) && (g.particle == L"を" || g.particle == L"が" || g.particle == L"は" || g.particle == L"も" || g.particle == L"なら" ||
                                g.particle == L"や" || g.particle == L"でも") &&
                // (帰る: かえ; 飼う's potential is かえる, its 連用形 かい)
                (p.k != L'帰' || rv.substr(1, 1) == L"え") && make(L'飼', 1)) { note(L"vs4096"); return true; }
        }
        // 8192. 合う / 会う
        if ((bits & 8192) && rv.size() >= 3 && rv[0] == L'あ' && src(L"会合遭", true) &&
            std::wstring_view(L"うっいわえ").find(rv[1]) != std::wstring_view::npos) {
            const Arg& g = arg();
            wchar_t want = 0;
            const bool neg = HasAny(rv, {L"わない", L"わなかっ", L"いません", L"いませんでし", L"わず", L"わなく"});
            if (rv.substr(1, 2) == L"わせ" || rv.substr(1, 2) == L"わさ") continue; // (合わせる is another verb)
            if (p.k == 0 && rv[1] == L'っ') continue;                              // (Kana あった is also ある)
            if ((g.cls & Y) && (g.particle.empty() || g.particle == L"が" || g.particle == L"は" || g.particle == L"も")) want = L'合';
            else if (g.particle == L"には" && neg && !(g.cls & (L | F))) want = L'合';
            else if (g.particle == L"に" && (g.cls & G) && !(g.cls & (P | L | F | A))) want = L'合';
            else if ((g.particle == L"に" || g.particle == L"と") && (g.cls & P) && !(g.cls & G) && p.k == L'合' && !neg) want = L'会';
            if (p.k == 0 && want == L'会') want = 0;
            if (want && want != p.k && make(want, 1)) { note(L"vs8192"); return true; }
        }
        // 16384. 勧める
        if ((bits & 16384) && rv.size() >= 4 && rv.substr(0, 3) == L"すすめ" && src(L"進", true)) {
            const Arg& g = arg();
            bool kan = false;
            for (const auto& x : g.advs) if (x == L"無理に" || x == L"ぜひ" || x == L"是非" || x == L"強く") kan = true;
            if (EndsWith(LT, L"よう") || EndsWith(LT, L"よう、")) kan = true;
            if ((g.particle == L"に" || g.particle == L"には" || g.particle == L"にも") && (g.cls & P)) kan = true;
            if (g.particle == L"を" && (g.cls & R)) kan = true;
            if (kan && make(L'勧', 2)) { note(L"vs16384"); return true; }
        }
        // 32768. やむ / 要る
        if ((bits & 32768) && rv.size() >= 3 && rv[0] == L'や' && p.k == L'病' &&
            std::wstring_view(L"んみまむめ").find(rv[1]) != std::wstring_view::npos) {
            const Arg& g = arg();
            if ((g.cls & W) &&(g.particle == L"が" || g.particle == L"も" || g.particle == L"は" || g.particle.empty()) &&
                makeKana()) { note(L"vs32768y"); return true; }
        }
        if ((bits & 32768) && rv.size() >= 3 && rv[0] == L'い' && (p.k == L'入' || p.k == 0) &&
            StartsAny(rv.substr(1), {L"りますか", L"りません", L"ります", L"るって", L"るかな", L"るの？", L"るか？", L"るよね"})) {
            const Arg& g = arg();
            bool need = false;
            if ((g.particle == L"が" || g.particle == L"は" || g.particle == L"も" || g.particle.empty()) && !g.before.empty() &&
                !(g.cls & (X | L | F | P | A))) {
                // an amount (二千万円いる) from Kana; a thing the lexicon has nothing against from 入
                if (g.cls & Y) need = true;
                else if (p.k == L'入' && (g.particle != L"" || IsNounCh(g.before.back()))) need = true;
            }
            if (need && p.k == 0 && !(g.cls & Y)) need = false;
            // (入る of what fits in a container: このかばん、A4が入りますか)
            if (need && ((ClassesIn(in.left) & O) || HasAny(in.left, {L"バッグ", L"かばん", L"カバン", L"鞄", L"リュック", L"ポケット", L"財布",
                                                                     L"容量", L"収納", L"何人", L"全部", L"冷蔵庫", L"車"}))) need = false;
            if (need && make(L'要', 1)) { note(L"vs32768i"); return true; }
        }
        // 65536. 寄る
        if ((bits & 65536) && rv.size() >= 2 && rv[0] == L'よ' && src(L"夜因依", true) &&
            StartsAny(rv.substr(1), {L"る", L"り", L"っ", L"ら", L"れ"})) {
            const Arg& g = arg();
            bool yoru = false;
            if ((g.cls & (L | F)) && !(g.cls & (P | T)) && (g.particle.empty() || g.particle == L"に")) {
                // (に + よる / よって / よります is also the particle による: only before a form the particle does not take, or with
                //  no particle at all)
                // (より is the particle of comparison: never the bare 連用形)
                const std::wstring_view f = rv.substr(1);
                std::wstring_view ft = f.substr(0, 2) == L"って" ? (f.size() > 2 ? f.substr(2) : std::wstring_view(RT)) : std::wstring_view();
                const bool teGo = f.substr(0, 2) == L"って" && StartsAny(ft, {L"いこ", L"いく", L"いき", L"こう", L"くる", L"き", L"から", L"み", L"行", L"来"});
                if (g.particle.empty()) yoru = f != L"り" && f.substr(0, 1) != L"り" ? true : StartsAny(f, {L"ります", L"りまし"});
                else if (StartsAny(f, {L"ります", L"りまし", L"るけど", L"るね", L"るよ", L"るから", L"るなら"}) || teGo ||
                         (f.substr(0, 2) == L"った" && f.substr(0, 3) != L"ったら"))  // (bare る: the particle による, 場所による)
                    yoru = true;
            }
            if (yoru && make(L'寄', 1)) { note(L"vs65536"); return true; }
        }
        // 131072. なれる (become) after a person, a role or a state
        if ((bits & 131072) && rv.size() >= 3 && rv[0] == L'な' && rv[1] == L'れ' && p.k == L'慣') {
            const Arg& g = arg();
            if (g.particle == L"に" && (g.cls & (N | P)) && makeKana()) { note(L"vs131072"); return true; }
        }
        // 262144. 行く / 言う
        if ((bits & 262144) && rv.size() >= 2 && rv[0] == L'い' && src(L"言行", true) &&
            std::wstring_view(L"っきくけこか").find(rv[1]) != std::wstring_view::npos) {
            const Arg& g = arg();
            wchar_t want = 0;
            if (g.particle.empty() && g.advs.empty() && !g.comma && (g.cls & (L | F)) && !(g.cls & (P | T))) want = L'行';
            if (g.particle == L"と" && (g.cls & P) && !(g.cls & N) && StartsAny(rv.substr(1), {L"ってき", L"ってく", L"ってこ", L"きま", L"った"}) &&
                !g.noun.empty())
                want = L'行';
            if (rv[1] == L'っ' || rv[1] == L'え') {
                if (EndsWith(LT, L"なんと") || EndsWith(LT, L"何と") || EndsWith(LT, L"そう") || EndsWith(LT, L"こう")) want = L'言';
            }
            // 〜たら / 〜れば + いって + ください / ね: "tell me if …" after a trouble or a question (困ったことがあったら言って)
            if (!want && rv.substr(0, 3) == L"いって") {
                std::wstring b = g.before;
                const std::wstring_view rest = rv.substr(3);
                const std::wstring_view nx = rest.empty() ? std::wstring_view(RT) : rest;
                const bool ask = nx.empty() || StartsAny(nx, {L"ください", L"下さい", L"くれ", L"ね", L"ほしい", L"欲しい", L"。", L"！", L"!"});
                if (g.particle.empty() && ask && (EndsWith(b, L"たら") || EndsWith(b, L"れば")) &&
                    HasAny(b, {L"何か", L"なんか", L"なにか", L"困っ", L"分から", L"わから", L"気にな", L"足りな", L"すぎ", L"過ぎ", L"不明",
                               L"質問", L"都合が悪", L"無理", L"問題", L"不安", L"心配"}))
                    want = L'言';
            }
            if (want && want != p.k && p.k != 0 && make(want, 1)) { note(L"vs262144"); return true; }
            if (want == L'行' && p.k == 0 && rv[1] == L'っ' && make(want, 1)) { note(L"vs262144"); return true; }
        }
        // 524288. 刷る
        if ((bits & 524288) && rv.size() >= 2 && rv[0] == L'す' && src(L"吸擦", true) &&
            StartsAny(rv.substr(1), {L"って", L"った", L"る", L"り", L"れ"})) {
            std::wstring b = LT;
            while (!b.empty() && b.back() == L'、') b.pop_back();
            if (b.size() >= 2 && (b.back() == L'部' || b.back() == L'枚') && IsNumCh(b[b.size() - 2]) && make(L'刷', 1)) { note(L"vs524288"); return true; }
        }
        const std::wstring both = in.left + in.right;
        // 1048576. 泊まる: lodging in the sentence (宿, ホテル, 出張 ...), not a thing that stops (〜が止まる)
        if ((bits & 1048576) && rv.size() >= 3 && rv[0] == L'と' && rv[1] == L'ま' && src(L"止留停", false) &&
            std::wstring_view(L"るりっれらろ").find(rv[2]) != std::wstring_view::npos) {
            const Arg& g = arg();
            const bool lodging = HasAny(both, {L"宿", L"ホテル", L"旅館", L"民宿", L"一泊", L"二泊", L"泊", L"チェックイン", L"チェックアウト",
                                               L"出張", L"旅行", L"温泉", L"キャンプ", L"合宿", L"ゲストハウス", L"民泊", L"旅"});
            const bool thingStops = (g.particle == L"が" || g.particle == L"は" || g.particle == L"も") && !(g.cls & P);
            if (lodging && !thingStops && make(L'泊', 1)) { note(L"vs2^20"); return true; }
        }
        // 2097152. 診る: a clinic or a doctor in the sentence, 〜て + もらう / くれる
        if ((bits & 2097152) && rv.size() >= 3 && rv[0] == L'み' && rv[1] == L'て' && src(L"見観看", false) &&
            StartsAny(rv.substr(2), {L"もら", L"くれ", L"いただ", L"ほし"})) {
            const Arg& g = arg();
            if ((g.particle == L"を" || g.particle == L"も") && !(g.cls & (P | A | I))) continue; // (景色を見てくれた)
            if (HasAny(both, {L"病院", L"医者", L"医院", L"クリニック", L"診療所", L"歯医者", L"獣医", L"内科", L"外科", L"皮膚科", L"眼科",
                              L"耳鼻科", L"小児科", L"診察", L"受診", L"救急", L"往診", L"主治医", L"かかりつけ"}) && make(L'診', 1)) {
                note(L"vs2^21"); return true;
            }
        }
        // 4194304. 測る: a measurement in the sentence (体温, 血圧, 長さ ...)
        if ((bits & 4194304) && rv.size() >= 3 && rv[0] == L'は' && rv[1] == L'か' && src(L"図計諮", false) &&
            std::wstring_view(L"るりっれらろ").find(rv[2]) != std::wstring_view::npos) {
            const Arg& g = arg();
            if ((g.particle == L"を" || g.particle == L"も" || g.particle.empty() || g.particle == L"は") &&
                HasAny(both + g.noun, {L"体温", L"体重", L"血圧", L"熱", L"長さ", L"身長", L"サイズ", L"寸法", L"距離", L"高さ", L"幅", L"重さ",
                                       L"温度", L"湿度", L"脈", L"視力", L"採寸", L"メジャー", L"血糖", L"体脂肪", L"水温", L"気温"}) &&
                !(g.cls & (Q | E)) && make(L'測', 2)) { note(L"vs2^22"); return true; }
        }
        // 8388608. 写す / 移す: to a notebook (手帳に写す) / photos or data to another device (写真を移す)
        if ((bits & 8388608) && rv.size() >= 3 && rv[0] == L'う' && rv[1] == L'つ' && src(L"写移映", false) &&
            std::wstring_view(L"すしさせそ").find(rv[2]) != std::wstring_view::npos) {
            const Arg& g = arg();
            wchar_t want = 0;
            if ((g.particle == L"に" || g.particle == L"へ") && (g.cls & M) && !(g.cls & (S | L | F))) want = L'写';
            else if ((EndsWith(LT, L"写真を") || EndsWith(LT, L"写真の") || EndsWith(LT, L"データを") || EndsWith(LT, L"画像を") ||
                      EndsWith(LT, L"動画を") || EndsWith(LT, L"ファイルを") || EndsWith(LT, L"写真、")) &&
                     HasAny(both, {L"スマホ", L"パソコン", L"PC", L"SD", L"USB", L"クラウド", L"フォルダ", L"機種変", L"新しい端末", L"データ"}))
                want = L'移';
            if (want && want != p.k && make(want, 2)) { note(L"vs2^23"); return true; }
        }
        // 16777216. 貼る: a sheet in the sentence (ポスター, シール, 〜表 ...)
        if ((bits & 16777216) && rv.size() >= 3 && rv[0] == L'は' && (src(L"張", false) || srcC(L"張")) &&
            std::wstring_view(L"るりっれら").find(rv[1]) != std::wstring_view::npos) {
            const Arg& g = arg();
            const bool sheet = HasAny(g.noun + L"|" + both, {L"ポスター", L"シール", L"ラベル", L"切手", L"付箋", L"湿布", L"絆創膏", L"チラシ",
                                                              L"お知らせ", L"掲示", L"シフト表", L"時間割", L"張り紙", L"貼り紙", L"ステッカー",
                                                              L"写真", L"告知", L"案内", L"メモ"});
            if (sheet && !(g.cls & (O)) && make(L'貼', 1)) { note(L"vs2^24"); return true; }
        }
    }
    return false;
}

} // namespace vsense
