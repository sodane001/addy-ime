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

#include "Collocation.h" // (v1.2.10: ConjOk, the conjugation check)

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
        if (tail <= r.size() && r.compare(r.size() - tail, tail, t, ke, tail) == 0) { // (v1.2.10: the Kana may be longer than the reading, ごけんと: ご検討いただければ)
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

// ================================================================================================================
// v1.2.10 (ADDY_TUNE verb1210, a sum of bits, default all; 0 = v1.2.9)
//
// Decide1210 goes on where Decide (vsense129) stops. Two parts:
//  (1) Groups1210: verbs with one reading and several spellings (とる 撮 / 取 / 録, しめる 締 / 閉, かった 勝 / 買 ...). For
//      every spelling the table lists the nouns it takes per particle (を / が / に / で), words anywhere in the sentence that
//      point to it, and the words it is followed by. The clause's verb is respelled only when the sentence has clear
//      evidence for another spelling and (next to) none for the present one. Unlike the collocation table the noun may
//      stand several clauses away (adverbs, places and times between: 夕焼けを|海で|とりました), may be the topic, or may
//      follow the verb (とまる|宿).
//  (2) sentence patterns: 〜てと|いった, 母に|いっておく, 遅くなる|なら|先に|いって is 言う; どこで / 千円で|かえる is 買える;
//      〜を〜に|かえる is 変える; 間に合うように|かえる is 帰る; forms no word has (空いましょう, 書いだ, 要れて, 〜を|裂ける) ...
//
// The verb's own object (or subject) decides: 写真を見ながら|メモを|とった is 取った although 写真 stands in the sentence, and
// 猫を飼っている友達に|餌を|かった is 買った. A sentence without evidence keeps the engine's choice.
//
// Bits:
//      1 言う / 行く
//      2 いい (not 言い), みたい (not 診たい), spellings the grammar rules out (空いましょう, 書いだ, 赤ない), は|知らない (走らない),
//        は|混んで (運んで), 初めて / 始めて, 測る / 図る, 話す / 離す, 癒える / 言える, 当たり / 辺り
//      4 買える / 帰る / 変える / 替える, 飼う
//      8 着る / 来る, 着く / つく
//     16 撮る / 取る / 録る, 写る / 映る / 移る
//     32 鳴く / 泣く, 鳴る / なる, 慣らす / 鳴らす
//     64 締める / 閉める / 占める, 開く / 空く, しまう
//    128 上る / 登る / 昇る, 上がる / 揚がる, 挙げる, 下りる / 降りる
//    256 直す / 治す, 張る / 貼る, 振れる / 触れる, 振る / 降る, 差す / 刺す / 指す
//    512 打つ / 売る, 吐く / 履く / 掃く, 腫れる / 晴れる
//   1024 勝つ / 買う, 破れる / 敗れる, 勝ち / 価値
//   2048 呼ぶ / 読む, 聞く / 効く / 利く, かたる (騙る)
//   4096 速い / 早い, 熱い / 暑い / 厚い, 重い / 思い
//   8192 描く / 書く / 掛ける, 弾く / 引く, 拭く / 吹く, むく (剥く) / 向く, 溶く / 解く
//  16384 立てる / 建てる, 泊まる / 止まる, 送る / 贈る / 遅れる, 勧める / 進める, 跳ぶ / 飛ぶ, 別れる / 分かれる, 押さえる / 抑える,
//        務める / 勤める / 努める, 超える / 越える
//  32768 冷ます / 覚ます, 現れる / 表れる, 診る, 会う / 合う, 済む / 住む, 載せる, 避ける, 亡くなる, 釣れる / 連れる, 漬ける,
//        詰める / 積む / 摘む, 酔う / 寄る / よる, 突かれる / 疲れる, 巻ける / 負ける
namespace vsense {
namespace v1210 {

enum Role : uint16_t { WO = 1, GA = 2, NI = 4, DE = 8, TO = 16, KARA = 32, WOS = 64, SUF = 128 };

struct SenseDef { const wchar_t* w; int len; const wchar_t* ev; }; // the spelling of the first `len` kana of the verb
struct GroupDef {
    int bit;
    const wchar_t* stem;   // the reading the spellings share
    wchar_t klass;         // conjugation of what follows (CollocationTable::ConjOk); 0 = `forms` alone
    const wchar_t* forms;  // " "-separated beginnings the rest must have (nullptr = none asked)
    int flags;             // 1 = Kana may be respelled; 2 = not after a te-form (also a subsidiary verb); 4 = not the potential
                           // form; 8 = を + the potential form is another verb (絵を掛ける)
    const wchar_t* extra;  // other present spellings that are never this verb's ("服:2" = 服 for the first 2 kana)
    SenseDef s[4];
};

// ev: sections "roles:words" separated by "|". Roles: を が に で と か (= から): the noun before that particle (は / も /
// no particle count as を and が; ヲ = only を itself); > the text after the clause starts with it; + an adverb before the verb;
// * a cue anywhere in the sentence; S a strong cue; ! a veto. #円 = a numeral + 円; @P = the lexicon's class P;
// ~賞 = any noun that ends with 賞 (a one-character word counts only on its own otherwise).
inline const std::vector<GroupDef>& Groups1210() {
    static const std::vector<GroupDef> g = {
        // 撮る / 取る / 録る
        { 16, L"と", L'r', nullptr, 0, nullptr, {
            { L"撮", 1, L"をが:証明写真 家族写真 全景 夜桜 雪 湖 港 夕景 ライブ 運動会 発表会 結婚式 様子 顔 表情 作品 商品 スライド 黒板 ホワイトボード 桜並木 紅葉狩り 風景写真 集合写真 記念写真 免許証の写真 一瞬 夜の街 雪だるま 写真 動画 ビデオ 映像 ムービー 映画 夜景 景色 風景 夕焼け 夕日 夕陽 朝日 朝焼け 日の出 日の入り 星空 星 月 満月 "
                        L"天の川 オーロラ 花火 桜 紅葉 虹 野鳥 鳥 レントゲン MRI CT ポートレート スナップ 一枚 ツーショット スリーショット "
                        L"自撮り 人物 ペット 猫 犬 電車 飛行機 料理 花 絶景 街並み 記念 プリクラ チェキ 瞬間 シーン "
                        L"笑顔 全身 被写体 夜空 イルミネーション 富士山 山 城 空 雲 雪景色 スクショ スクリーンショット 証拠 "
                        L"滝 建物 スイーツ 商品写真 自分 セルフィー 記念日 横顔 後ろ姿 寝顔|"
                        L"で:スマートフォン iPhone アイフォン 望遠 望遠レンズ 広角 セルフタイマー タイマー 逆光 接写モード カメラ スマホ 携帯 一眼レフ デジカメ ミラーレス レンズ 三脚 ビデオカメラ ドローン 自撮り棒 フィルム モノクロ "
                        L"白黒 高画質 写真館 連写 接写|"
                        L"S:ズーム 望遠 一眼 写真館 カメラマン 写真家 シャッターチャンス セルフタイマー 画質 ブレて ピンぼけ 映え カメラ シャッター 一眼レフ デジカメ ミラーレス 三脚 フラッシュ 自撮り 逆光 被写体 夜モード 画素 手ブレ 手ぶれ "
                        L"ピント アングル 構図 撮影 連写 写真 動画 夜景 夕焼け 星空 花火 集合写真 記念写真 インスタ シャッタースピード "
                        L"高画質 露出 レンズ|>:写真 動画 ビデオ 映像 画像|+:きれいに 綺麗に|*:送って 見せて 載せ アップ" },
            { L"取", 1, L"+:早めに|をが:~賞 ~点 ~権 ~証 グランプリ 貝 蜜 卵 板書 天下 天引き 首位 トップ 覇権 年休 代休 振休 半休 アポイント 休み時間 仮眠 朝食 昼食 夕食 ミネラル ビタミン 鉄分 カルシウム たんぱく質 塩分 糖分 カロリー 休み 有給 有休 休暇 休業 育児休業 育休 産休 休憩 免許 資格 許可 予約 連絡 メモ ノート 席 場所 時間 睡眠 食事 栄養 水分 賞 メダル 一位 "
                        L"優勝 点 点数 満点 単位 データ 統計 アンケート 見積もり 見積 バランス 責任 コミュニケーション 汚れ しみ シミ 染み "
                        L"ゴミ ごみ ほこり 埃 カビ 水垢 角質 メイク 化粧 油 焦げ 毛玉 毛 シール ボタン 痛み 疲れ 熱 しわ 傷 筋 ヘタ 種 骨 皮 "
                        L"アク 灰汁 手 年 歳 年齢 相撲 出前 新聞 電話 受話器 注文 蓋 ふた 帽子 眼鏡 メガネ マスク 塩 ソース お皿 皿 箸 "
                        L"リモコン 荷物 本 中身 間 距離 間隔 スペース 税金 手数料 料金 お金 代金 会費 証明書 住民票 パスポート ビザ 特許 "
                        L"天下 政権 主導権 ボール 球 リズム 拍子 音頭 指揮 舵 対策 措置 手段 態度 行動 ポーズ 進路 段取り アポ 契約 仕事 "
                        L"跡 コピー 控え 記録 脈 平均 揚げ足 機嫌 ご機嫌 疲労 臭い におい 匂い 水気 湿気 雑草 サビ 錆 ネジ キャップ 殻 芽 葉 "
                        L"電池 フィルター カバー 部品 奨学金 補助金 給料 ポイント クーポン 会員 アカウント 確認 裏 許し 了解 承諾 同意 "
                        L"データ バックアップ 履歴 ログ 位置 主役 天井 新人王 ファウル リード 客 チケット 部屋 宿 ホテル 値段 金|"
                        L"に:手|>:休み 予約 免許 資格 連絡 メモ 年" },
            { L"録", 1, L"を:番組 ドラマ アニメ 特番 紅白 深夜番組 ラジオ番組 歌番組 朝ドラ 大河ドラマ 音源 デモテープ インタビュー 鼻歌 弾き語り 環境音 自分の声 音 音声 声 歌 音楽 ラジオ 演奏 会話 通話 曲 ナレーション 鳴き声 肉声|"
                        L"で:マイク レコーダー ボイスレコーダー ボイスメモ 録音機|S:録画 予約録画 ハードディスク ブルーレイ 録音 マイク レコーダー ボイスメモ 宅録|>:音声 録音" } } },
        // 鳴く / 泣く
        { 32, L"な", L'k', nullptr, 0, nullptr, {
            { L"鳴", 1, L"が:ヒバリ キジ 文鳥 ひな 雛 子牛 ヤギ 鹿 シカ キツネ 狐 ウシガエル アマガエル ツクツクボウシ クマゼミ アブラゼミ @A 鳥 小鳥 野鳥 カラス スズメ すずめ ツバメ 鳩 ハト ウグイス うぐいす 鶯 セミ 蝉 カエル 蛙 鈴虫 コオロギ こおろぎ 虫 "
                        L"羊 牛 馬 猿 サル ニワトリ 鶏 ひよこ ヒヨコ 野良猫 子猫 フクロウ ホトトギス キリギリス ヒグラシ カモメ オオカミ 狼 "
                        L"カナリア アヒル カモ カッコウ|*:犬 猫 鳥 小鳥 インコ 鶏 ニワトリ カエル セミ|+:夜中に 一晩中 明け方 早朝 朝から|S:ミンミン ワンワン ニャー にゃあ 鳴き声 コケコッコー チュンチュン" },
            { L"泣", 1, L"が:@P 赤ちゃん 子供 子ども 赤ん坊 園児 息子 娘 弟 妹 甥 姪 女の子 男の子 新入生 自分 目|"
                        L"S:寂しく 辛く つらく 痛く 注射 失敗 負けて お別れ 映画 ドラマ 感動 涙 赤ちゃん 悲し 嬉し 卒業式 結婚式 失恋 怒られ 叱られ 寂し 夜泣き 転んで 迷子 悔し 死ん 死な 亡くな 別れ|"
                        L"に:赤ちゃん 子供 子ども|で:映画 ドラマ" } } },
        // 締める / 閉める / 占める
        { 64, L"しめ", L'1', nullptr, 0, nullptr, {
            { L"締", 1, L"をが:靴紐 腰紐 蝶ネクタイ まわし ハーネス ヘルメット あごひも 財布 一日 一年 大会 ねじ ネジ ボルト ナット ベルト シートベルト ネクタイ 帯 ひも 紐 靴ひも 脇 気 財布の紐 鉢巻き はちまき ふんどし 会 "
                        L"宴会 予算 レジ 売上 売り上げ 帳簿 金額 魚 サバ 鯖 アジ 家計 手綱 会計 契約 会議 飲み会 腹筋 お尻 給料 月 決算 請求 "
                        L"髪 褌 パッキン 金具 ビス|で:一言 ひとこと 挨拶 あいさつ 乾杯 言葉 スピーチ ラーメン デザート 握手 一本締め 〆 "
                        L"ドライバー レンチ スパナ 六角レンチ|S:ねじ ネジ ボルト ナット ベルト ネクタイ 釣り上げた 脇|"
                        L"+:きつく 固く きゅっと ぎゅっと|"
                        L"に:月末 二十日" },
            { L"閉", 1, L"をが:遮断機 踏切 受付 天窓 勝手口 正門 裏門 防火扉 ハッチ ボンネット ゲート 温室 倉庫 ドア 窓 扉 店 お店 蓋 ふた フタ カーテン 鍵 門 シャッター 蛇口 引き出し 戸 引き戸 栓 元栓 雨戸 ファスナー チャック "
                        L"襖 ふすま 障子 部屋 玄関 冷蔵庫 トランク 箱 瓶 ガス 水道 窓口 校門 改札 口 目 口座 会社 工場 店舗 バルブ コック "
                        L"網戸 ジッパー ロッカー 金庫 本 ブラインド 自動ドア 車庫 プール 閉店|"
                        L"で:|S:戸締まり 戸締り|+:ぴったり ばたんと バタンと" },
            { L"占", 1, L"を:割合 大部分 大半 過半数 多数 大多数 上位 一位 首位 #割 #% #％ #パーセント #分の一 位置 地位 ウエイト 半数 約半分 半分以上 "
                        L"面積 シェア|に:上位" } } },
        // 開く / 空く (あく)
        { 64, L"あ", L'k', nullptr, 4, nullptr, {
            { L"開", 1, L"が:ドア 窓 店 お店 鍵 蓋 ふた フタ 箱 口 目 扉 カーテン 引き出し 袋 瓶 缶 封 冷蔵庫 玄関 門 シャッター 幕 ファイル ページ "
                        L"穴 段ボール トランク 鞄 かばん 財布 ロック 金庫 栓 キャップ ジッパー チャック ファスナー 傘 アプリ サイト メール "
                        L"@F|か:朝 午前 朝早く|S:店 お店 窓口 避難所 施設 役所 市役所 区役所 銀行 郵便局 図書館 病院 薬局 スーパー コンビニ 営業 開店 閉店 定休日 診療" },
            { L"空", 1, L"が:ベッド 病床 駐輪場 更衣室 シャワー 乾燥機 カウンター 窓側 通路側 スタジオ グラウンド 時間帯 予約枠 和室 余白 期間 日数 日にち ブランク #日 #週間 #か月 #年 #時間 #分 席 座席 時間 予定 間 間隔 部屋 会議室 お腹 おなか 手 駐車場 日程 スケジュール 距離 隙間 すき間 スペース 枠 空き "
                        L"予約 トイレ 車両 個室 シフト ロッカー 台 ベンチ 机 椅子 テーブル 空室|"
                        L"S:空席 空室 満席 満室 予約 席 座席" } } },
        { 64, L"あけ", L'1', nullptr, 0, nullptr, {
            { L"開", 1, L"を:ドア 窓 店 お店 鍵 蓋 ふた フタ 箱 口 目 扉 カーテン 引き出し 袋 瓶 缶 封 封筒 冷蔵庫 玄関 門 シャッター 幕 ファイル ページ "
                        L"穴 段ボール トランク 鞄 かばん 財布 ロック 金庫 栓 キャップ ジッパー チャック ファスナー 包み プレゼント 荷物 雨戸 網戸 "
                        L"ワイン ビール ボトル 缶詰 シート 小包 お菓子 弁当" },
            { L"空", 1, L"をが:期間 日数 日にち 余白 ブランク 行間 車間 車間距離 席 座席 時間 予定 間 間隔 部屋 お腹 おなか 手 日程 スケジュール 距離 隙間 すき間 スペース 枠 一行 二行 一席 一日 半日 "
                        L"予約 #時間 #日 #週間 #か月 #ヶ月 #分 #メートル #センチ #行 #回 #席 #人分 #日間|"
                        L"+:以上 くらい ほど" },
            { L"明", 1, L"が:夜 年 梅雨 喪 年度 週 連休 休み 育休 産休|S:年明け 梅雨明け" } } },
        // 上る / 登る / 昇る
        { 128, L"のぼ", L'r', nullptr, 0, nullptr, {
            { L"登", 2, L"にを:山 木 崖 岩 岩壁 壁 はしご 梯子 富士山 頂上 山頂 尾根 沢 雪山 高尾山 登山道 てっぺん 筑波山 アルプス 山道 ジャングルジム "
                        L"電柱 煙突 塔|S:登山 山頂 頂上 富士山 山小屋" },
            { L"上", 2, L"をに:坂 坂道 階段 石段 スロープ 川 屋根 話題 食卓 議題 俎上 噂 屋上 展望台 #円 #人 #件 #億 #万 #割 #% #％ #パーセント #台 #トン "
                        L"数 額 規模 #個 #点 #兆円 #億円 #万円 #万人 #千人 #倍 多数 頭 血" },
            { L"昇", 2, L"が:日 太陽 朝日 月 煙 気球|に:天 空" } } },
        // 上がる / 揚がる, 上げる / 挙げる / 揚げる
        { 128, L"あが", L'r', nullptr, 0, nullptr, {
            { L"揚", 1, L"が:天ぷら てんぷら 唐揚げ から揚げ コロッケ とんかつ カツ フライ ポテト フライドポテト ドーナツ 春巻き かき揚げ 凧 旗 花火 "
                        L"ちくわ エビフライ 海老 油揚げ 串カツ" },
            { L"上", 1, L"が:~費 ~率 ~価 ~量 ~額 ~税 ~圧 使用料 手数料 入園料 電気料金 水道代 バス代 知名度 満足度 認知度 完成度 濃度 体力 学力 能力 集中力 数値 平均値 息 熱 温度 気温 値段 料金 給料 物価 成績 順位 腕 テンション 気分 血圧 株価 幕 雨 湿度 速度 家賃 税金 声 歓声 手 体温 "
                        L"室温 水位 利益 売上 売り上げ 効率 価格 地位 レベル 士気 雰囲気 意識 時給 金利 率 電気代 ガス代 血糖値 数値 評価 人気 "
                        L"生産性 スピード 学校 小学校 娘 息子 子 部屋 二階 陸 風呂 お風呂 プール 舞台 階段 煙 湯気 炎 日 気持ち やる気 単価 "
                        L"光熱費 食費 ガソリン代 月謝 会費 保険料 難易度 精度 確率 予算 コスト 費用|に:二階 屋上 部屋 舞台 土俵 小学校 座敷 陸" } } },
        { 128, L"あげ", L'1', nullptr, 2, nullptr, {
            { L"挙", 1, L"を:事例 実例 代表例 名前 項目 案 アイデア 魅力 書籍 例文 国名 挙式 弱点 疑問点 注意点 例 候補 理由 式 結婚式 全力 犯人 証拠 具体例 名 勝利 一勝 #勝 成果 実績 功績 条件 問題点 課題 特徴 メリット デメリット "
                        L"利点 欠点 国 長所 短所 総力 要因 原因 祝言 改善点 反省点" },
            { L"揚", 1, L"を:天ぷら てんぷら 唐揚げ から揚げ コロッケ とんかつ カツ フライ ポテト フライドポテト ドーナツ 春巻き かき揚げ 凧 エビ 海老 "
                        L"芋 豚肉 鶏肉 茄子|で:油 高温 #度 低温|S:天ぷら 唐揚げ から揚げ 揚げ物 揚げ油 衣" },
            { L"上", 1, L"を:~率 ~価 ~量 使用料 手数料 満足度 認知度 完成度 体力 学力 能力 集中力 温度 値段 料金 給料 成績 順位 腕 声 顔 頭 スピード 速度 音量 ボリューム 利益 売上 売り上げ 効率 価格 レベル 士気 "
                        L"精度 画質 荷物 腰 足 幕 志望校 ピッチ ペース 時給 家賃 予算 熱 火力 設定温度 体温 成功率 知名度 確率 生産性 テンション" } } },
        // 直す / 治す
        { 256, L"なお", 0, L"さ し す せ そ ら り る れ っ", 2, nullptr, {
            { L"直", 2, L"をが:~癖 ~機 ~器 ~方 字 文法 訳 翻訳 漢字 敬語 言い方 話し方 歩き方 食べ方 くせ毛 ネクタイ 襟 位置 角度 順番 配置 配線 水道 トイレ 給湯器 冷蔵庫 電子レンジ カメラ イヤホン 充電器 ファスナー チャック ふすま 雨どい フェンス 橋 道路 穴 へこみ タイヤ ブレーキ エンジン 入れ歯 靴底 ヒール 裾 画面 キーボード マウス 回線 調子 資料 レポート プログラム コード サーバー サイト 巻き肩 噛み癖 夜型 遅刻癖 浪費癖 悪いところ 態度 ゆがみ 歪み 猫背 姿勢 癖 くせ 髪型 髪 寝癖 化粧 服装 フォーム 持ち方 書き方 文章 間違い 誤字 計算 機嫌 ご機嫌 仲 故障 時計 "
                        L"自転車 車 エアコン パソコン 屋根 雨漏り 壁 靴 傘 傾き ずれ ズレ 座り方 言葉遣い 発音 偏食 好き嫌い ミス 不具合 バグ 設定 "
                        L"プリンター 洗濯機 テレビ スマホ 蛇口 水漏れ パンク 眼鏡 おもちゃ 椅子 ドア 鍵 機械 表現 原稿 誤植 リズム 生活リズム 食い違い "
                        L"だらしなさ 性格 口癖 誤り 欠点 作文 答案" },
            { L"治", 2, L"をが:風 ~病 ~炎 ~症 ~痛 ~疹 寝違え 吐き気 めまい アレルギー 靴擦れ 靴ずれ あせも 日焼け 擦り傷 切り傷 たんこぶ 打撲 麻痺 ものもらい 結膜炎 かぶれ 関節痛 神経痛 生理痛 歯痛 耳鳴り うつ病 がん 癌 糖尿病 高血圧 気管支炎 喘息 ぜんそく 扁桃腺 副鼻腔炎 皮膚病 風邪 病気 怪我 けが ケガ 傷 虫歯 歯 腰痛 頭痛 肩こり 熱 咳 せき 喉 のど 水虫 便秘 鼻炎 花粉症 アトピー 捻挫 骨折 口内炎 胃 "
                        L"腰 膝 火傷 やけど ニキビ にきび 肌荒れ しびれ 二日酔い 船酔い いびき 不眠症 痔 病 腹痛 胃痛 湿疹 じんましん 鼻水 "
                        L"下痢 発熱 インフルエンザ 痛み 筋肉痛 ぎっくり腰 足首 指 体 からだ 目 耳 肌 あざ しもやけ 冷え性 不眠 炎症 症状 "
                        L"しゃっくり 皮膚炎 肺炎 貧血 歯周病 うつ 犬の病気 犬" } } },
        // 貼る / 張る
        { 256, L"は", L'r', nullptr, 0, nullptr, {
            { L"貼", 1, L"をが:~札 ~表 名前シール 防犯フィルム ウォールステッカー 目隠しシート 冷却シート 冷えピタ 切り抜き 広告 求人 時刻表 URL 掲示 ポスター シール ラベル 切手 付箋 湿布 絆創膏 チラシ お知らせ シフト表 時間割 ステッカー 写真 告知 案内 メモ 紙 値札 テープ "
                        L"カイロ 壁紙 リンク お札 フィルム 保護フィルム 画像 証紙 印紙 収入印紙 ワッペン 和紙 名札 マスキングテープ ガムテープ パック "
                        L"プリント 予定表 地図 カレンダー 折り紙 貼り紙 張り紙 QRコード ばんそうこう カバー|"
                        L"に:掲示板 冷蔵庫 封筒 ノート 履歴書 アルバム|S:のり 糊 両面テープ セロテープ 画びょう 掲示板" },
            { L"張", 1, L"をが:インデックス ~網 ~幕 テント 障子 網戸 ネット ロープ 糸 弦 氷 根 胸 肩 声 見栄 意地 論陣 クモの巣 蜘蛛の巣 水 お湯 湯 お腹 おなか 腹 タイル 床 板 "
                        L"床板 フローリング 芝 芝生 ビニールシート 幕 ガット 陣 気 緊張 筋肉 乳 頬 伏線 煙幕 バリケード 天井 ふすま 襖 畳 網 綱 "
                        L"テニスラケット キャンバス 帆 体 薄氷 値 #円|S:障子 網戸 テント" } } },
        // 差す / 刺す / 指す
        { 256, L"さ", L's', nullptr, 0, nullptr, {
            { L"差", 1, L"をが:~傘 ビニール傘 折り畳み傘 折りたたみ傘 チーク SDカード メモリ USBメモリ 電源プラグ アダプター 延長コード 傘 かさ 日傘 目薬 水 油 鍵 プラグ コンセント ケーブル USB 充電器 カード 口紅 日 光 影 朝日 西日 嫌気 魔 眠気 赤み LANケーブル "
                        L"イヤホン ストロー コード アンテナ線 電源|に:コンセント ポート パソコン 差し込み口 鍵穴|S:コンセント プラグ ケーブル" },
            { L"刺", 1, L"に:蚊 蜂 ハチ 虫 とげ トゲ 針 クラゲ サソリ ブヨ アブ ナイフ 串 フォーク ピン 胸 指 足|"
                        L"が:とげ トゲ 針 棘 骨 釘 画びょう 言葉|を:針 串 釘 画びょう ピン 画鋲 ナイフ フォーク 肉 とどめ|で:ナイフ 針 包丁 串|S:蚊 蜂 ハチ 注射" },
            { L"指", 1, L"が:針 矢印 時計の針 短針 長針 磁石 言葉|を:方向 方角 北 南 東 西 #時 将棋 図 文字 場所 意味 出口|ヲ:こと" } } },
        // 触れる / 振れる
        { 256, L"ふれ", L'1', nullptr, 0, nullptr, {
            { L"振", 1, L"に:円安 円高 プラス マイナス 左右 上下 極端 高値 安値 強気 弱気 右 左 両極|が:針 相場 値 数値 バット 目盛り" },
            { L"触", 1, L"に:手 肌 話題 心 空気 目 法 法律 自然 文化 外気 作品 問題 件 指 人 折 芸術 核心 本物 美術 点 感情 怒り 逆鱗 優しさ 温かさ" } } },
        // 打つ / 売る (うって, うった)
        { 512, L"う", 0, L"った って っち っと", 0, nullptr, {
            { L"打", 1, L"をが:釘 くぎ クギ ボール 球 ホームラン ヒット ワクチン 注射 点滴 頭 腰 尻 お尻 膝 ひざ 肘 ひじ 背中 胸 足 腕 顔 手 太鼓 鐘 "
                        L"そば 蕎麦 うどん 寝返り 相槌 相づち あいづち 水 文字 文章 メール 番号 パスワード キーボード 杭 点 句読点 タイムカード ピリオド "
                        L"終止符 麻酔 碁 麻雀 パチンコ 芝居 電報 逃げ 先手 策 対策 後頭部 額 おでこ すね 肩 鼻 顎 あご 全身 コンクリート 刀 チャット "
                        L"コマンド シュート スマッシュ サーブ 変化球 バッター 銅鑼|に:床 壁 机 地面 角 階段|で:ハンマー 金づち 金槌 トンカチ バット "
                        L"パソコン キーボード|>:ところ 場所 箇所 跡|"
                        L"S:転ん ぶつけ 転倒 腫れ バット 予防接種 ハンマー 金づち 金槌 トンカチ 打撲 あざ 青あざ" },
            { L"売", 1, L"をが:~券 ~品 家 車 土地 株 本 服 古着 商品 野菜 チケット 中古 不用品 バッグ 時計 切符 弁当 お弁当 パン 花 食品 薬 お土産 在庫 ゲーム 金 "
                        L"宝石 マンション 権利 喧嘩 けんか 恩 媚 ブランド品 自転車 バイク 家具 着物 商売道具 古本 グッズ 製品 アイス たばこ 酒 "
                        L"チケット 新品 切手 パソコン スマホ|で:#円 フリマ メルカリ オークション 店 市場 露店 ネット 道端 駅前 高値 安値 定価 値段 価格 "
                        L"コンビニ スーパー 売店 自販機 直売所 フリマアプリ ドラッグストア|に:業者 人 店 質屋 古本屋|"
                        L"S:メルカリ フリマ 買取 買い取り 値段 売れ残り 売り切れ 販売 値上げ 値下げ|+:高く 安く|>:店 お金 商品" } } },
        // 履く / 吐く / 掃く
        { 512, L"は", L'k', nullptr, 0, nullptr, {
            { L"履", 1, L"をが:靴 靴下 ズボン パンツ スカート ジーンズ デニム ブーツ サンダル スリッパ ヒール ハイヒール 下駄 草履 タイツ ストッキング "
                        L"スニーカー パンプス 長靴 上履き 下履き おむつ オムツ パンスト レギンス スパッツ 袴 革靴 ローファー 足袋 スキー靴 登山靴 "
                        L"運動靴 短パン 半ズボン 下着 ショートパンツ ショーツ チノパン スラックス 厚底 ミュール 地下足袋 スケート靴|"
                        L"S:靴 靴下 ズボン スカート ジーンズ サンダル スリッパ ブーツ スニーカー ヒール サイズ 試着" },
            { L"吐", 1, L"をが:飲んだもの 食べた物 痰 たん 唾液 白い息 愚痴 罵声 悪態 本心 泣き言 墨 炎 糸 胆汁 @A 血 息 嘘 弱音 つば 唾 食べ物 ミルク 母乳 毛玉 ため息 溜息 胃液 暴言 本音 煙 朝食 朝ごはん 晩ごはん 胃の中 食べたもの 毒 "
                        L"気持ち悪く|"
                        L"S:飲みすぎ 飲み過ぎ 食べすぎ 食べ過ぎ 二日酔い 吐き気 下痢 発熱 高熱 嘔吐 気持ち悪 気分が悪 胃腸炎 ノロ つわり 車酔い 船酔い "
                        L"食中毒 夜中に 食あたり 熱が出 腹痛 お腹が痛 むせ 牛乳を|+:回も 何回も 急に 突然 何度も|か:今朝 昨日 昨夜 ゆうべ 朝 夜中" },
            { L"掃", 1, L"を:床 庭 落ち葉 玄関 廊下 ごみ ゴミ 枯れ葉 道 階段 部屋 ほこり 教室 家の前 ちり 店先 歩道|で:ほうき 箒|S:ほうき 箒 ちりとり" } } },
        // 腫れる / 晴れる
        { 512, L"はれ", L'1', nullptr, 0, nullptr, {
            { L"腫", 1, L"がに:~腺 足 顔 目 まぶた 瞼 喉 のど 歯茎 歯ぐき 手 指 足首 手首 膝 ひざ 肘 頬 ほっぺ 唇 リンパ リンパ腺 扁桃腺 扁桃 傷 傷口 患部 首 耳 腕 "
                        L"くるぶし おでこ 額 甲 ところ 箇所 部分 関節 皮膚 肝臓 すね 打ったところ 刺されたところ ほほ 親知らず 目元 粘膜 #か所|"
                        L"S:刺さ ぶつけ 捻挫 骨折 パンパン 打った 打撲 虫歯 蚊 蜂 抜歯 アレルギー 炎症 扁桃 痛み|+:赤く" },
            { L"晴", 1, L"がは:空 天気 明日 あした 今日 きょう 昨日 週末 午後 午前 夕方 土曜 日曜 地方 疑い 心 気分 気持ち 霧 雲 疑惑 気 当日 午前中 来週 #日 #月 "
                        L"土曜日 日曜日 朝 一日 東京 沖縄 全国的|S:天気 雨 台風 洗濯 予報 曇 くもり 傘 遠足 運動会 ピクニック 空 雪 花見 気温" } } },
        // 勝つ / 買う (かって, かった)
        { 1024, L"か", 0, L"った って っち っと", 0, nullptr, {
            { L"勝", 1, L"に:~戦 一回戦 二回戦 三回戦 準々決勝 対戦相手 高校 格上 年上 世界 孤独 ウイルス 暑さ 寒さ プレッシャー 重圧 緊張 睡魔 食欲 AI コンピューター 将棋 囲碁 オセロ トランプ 麻雀 賭け ギャンブル 緒戦 試合 決勝 準決勝 勝負 チーム 相手 敵 ライバル 強豪 王者 チャンピオン 裁判 選挙 ゲーム レース 戦い 戦争 戦 じゃんけん ジャンケン "
                        L"誘惑 欲 初戦 リーグ戦 延長戦 巨人 阪神 カープ ソフトバンク 強敵 優勝候補 訴訟 病気 眠気 前回王者 日本 ブラジル ドイツ "
                        L"スペイン 韓国 アメリカ 兄 弟 先輩 父|"
                        L"が:チーム 白組 赤組 紅組 白 赤 巨人 阪神 日本 母校 横綱 どちら どっち 日本代表 代表 先攻 後攻 応援しているチーム うちのチーム カープ "
                        L"ホークス 大関|"
                        L"で:~戦 試合 予選 大会 ストレート フルセット 反則 不戦 延長戦 接戦 ぎりぎり ギリギリ コールド アウェー #対一 #対二 #対三 #対四 #対零 #対〇 #対五 #対六 #対七 #対八 #対九 #点差 点差 判定 逆転 延長 PK戦 PK 大差 僅差 直接対決 決勝 ホーム|"
                        L"S:スコア 得点 失点 甲子園 日本代表 オリンピック 五輪 金メダル 勝負 ロスタイム ライバル 一回戦 二回戦 準々決勝 ランキング 巨人 阪神 ヤクルト ホークス 白組 紅組 赤組 ババ抜き トランプ 麻雀 競馬 試合 決勝 優勝 対戦 連勝 連敗 負け リレー 野球 サッカー バスケ テニス 相撲 将棋 囲碁 オセロ じゃんけん ジャンケン 大会 "
                        L"トーナメント ワールドカップ 逆転 点差 相手チーム 初戦 ゴール シュート 連覇 綱引き 騎馬戦 裁判 選挙|"
                        L"*:チーム 監督 選手 ファン 応援|>:負け 日の 試合 チーム" },
            { L"買", 1, L"を:@C @M 物 もの 家 車 服 本 野菜 お菓子 薬 チケット 土地 株 靴 バッグ お土産 食材 飲み物 弁当 パン 花 水 プレゼント グッズ ゲーム "
                        L"スマホ パソコン 家具 家電|"
                        L"が:値段 もの 物 服 靴|"
                        L"に:兄 弟 姉 妹 父 友達 両親 祖母 孫 母 娘 息子 子供 妻 夫 彼女 彼氏 自分用 お土産 プレゼント 誕生日|"
                        L"で:#円 店 スーパー コンビニ ネット 通販 デパート セール 百均 市場 本屋 売店 薬局 駅 フリマ メルカリ バーゲン アウトレット どこ 免税店|"
                        L"S:値段 レシート セール 割引 バーゲン 定価 レジ 買い物 新品 中古|"
                        L">:Tシャツ タオル グッズ 帽子 ユニフォーム 本棚 ゲーム ケーキ 牛乳 卵 肉 魚 ばかり 服 本 靴 お土産 野菜 商品 もの 物 店 お菓子 弁当 パン 花 バッグ 薬 チケット 車 家 パソコン スマホ プレゼント" } } },
        // 破れる / 敗れる
        { 1024, L"やぶれ", L'1', nullptr, 0, nullptr, {
            { L"破", 2, L"が:~袋 ~紙 ~網 ビニール袋 ごみ袋 ゴミ袋 紙袋 クッション ソファ 座布団 枕カバー 椅子の座面 エプロン パジャマ ワンピース セーター 靴の底 ルール 協定 契約 袋 紙 服 網 ズボン 靴下 軍手 手袋 タイツ ストッキング ビニール 障子 カーテン シーツ 本 ページ 皮 膜 鼓膜 ポケット 裾 布 布団 風船 "
                        L"シャツ スカート ジーンズ 靴 傘 ネット 革 段ボール 箱 封筒 包装 包み紙 表紙 約束 夢 恋 血管 水道管 沈黙 平和 均衡 生地 浮き輪 "
                        L"ボール 地図 お札 レジ袋 マスク 網戸 テント 膝 ふすま 着物 上着 カバー 写真 ノート 切符 水ぶくれ|S:縫 穴 テープで 引っかけ" },
            { L"敗", 2, L"が:横綱 大関 力士 チーム 選手 日本 代表 日本代表 母校 王者 候補 候補者 優勝候補 現職 前回王者 巨人 阪神 強豪|"
                        L"に:~戦 チーム 日本 アメリカ 韓国 強敵 敵 王者 格下 若手 新人 試合 決勝 準決勝 相手 戦 選挙 ライバル 強豪 勝負 競争 戦い 初戦 決勝戦 裁判 戦争 恋|"
                        L"で:回戦 初戦 決勝 準決勝 延長 予選 大会 トーナメント 初日 PK戦 #回戦 #対一 #対二 #対三 #対〇|"
                        L"S:決勝 準決勝 優勝 回戦 初戦 トーナメント 王者 横綱 惜しくも 接戦 予選 金星 番狂わせ 甲子園" } } },
        // 呼ぶ / 読む (よんで, よんだ)
        { 2048, L"よ", 0, L"んで んだ んど んじ", 0, nullptr, {
            { L"呼", 1, L"ヲ:~員 ~師 ~官 ~士 ~者 @P 救急車 タクシー 警察 パトカー 業者 店員 助け 係員 社員 名前 友人 ヘルパー 修理業者 管理人 医師 レッカー 消防車 代行 応援 ゲスト "
                        L"人 名 人たち 友だち ペットシッター ベビーシッター マネージャー 責任者 駅員 警備員 獣医 専門家 親戚 担任|"
                        L"で:ベル 呼び鈴 チャイム フロント アプリ 携帯 合図 笛 名字 苗字 旧姓 愛称 フルネーム 本名 呼び捨て インカム マイク 内線 大声 ナースコール ボタン ブザー 放送 電話 名前 ニックネーム 下の名前 無線 大きな声 小声 あだ名 館内放送 "
                        L"スマホのアプリ|と:ちゃん さん くん|"
                        L"S:用があるとき 用があれば 用事があ 手が足りな 具合が悪く 緊急時 インカム ナースコール 呼び出し 何かあったら 何かあれば 困ったら 困ったことがあ わからなかったら 分からなかったら トラブルがあ "
                        L"問題があ 緊急|+:大声で" },
            { L"読", 1, L"をが:~書 ~誌 ~紙 ~本 ~集 手相 顔色 手の内 流れ 展開 本文 台詞 セリフ 歌詞 譜面 文 段落 #章 #話 解説 書評 週刊誌 ライトノベル 伝記 エッセイ 随筆 古典 歴史小説 時代小説 図鑑 辞書 取扱説明書 取説 規則 条文 法律 プリント 回覧板 掲示板 投稿 バーコード 本 原作 小説 漫画 マンガ 新聞 雑誌 記事 手紙 メール 説明書 資料 論文 マニュアル 絵本 文章 字 漢字 空気 台本 報告書 注意書き 規約 "
                        L"ブログ 詩 お経 楽譜 脚本 原稿 作品 教科書 参考書 レシピ 看板 コメント 口コミ レビュー 感想 心 行間 先 文庫 文庫本 シリーズ "
                        L"続き 一冊 全巻 英文 聖書 書類 契約書 チャット LINE メッセージ 通知 案内 お知らせ 推理小説 物語 童話 日記 広報 ニュース "
                        L"チラシ 目次 前書き あとがき #冊 #巻 #ページ #行 質問文 問題文 問題 俳句 短歌 レポート 企画書 議事録|"
                        L"で:図書館 電子書籍 キンドル 声に出して 新聞 本 雑誌 記事|"
                        L"S:図書館 小説 漫画 マンガ 絵本 読書 ページ 感想文 説明書 マニュアル 新聞 記事 本 作家 著者 主人公 レビュー|"
                        L">:本 小説 記事 漫画 新聞" } } },
        // 効く / 聞く / 利く
        { 2048, L"き", L'k', nullptr, 0, nullptr, {
            { L"聞", 1, L"を:話 音楽 曲 声 音 歌 ラジオ 意見 質問 理由 説明 道 名前 住所 噂 感想 事情 言い訳 相談 連絡先 電話番号 講義 授業 講演 愚痴 悩み 文句 "
                        L"CD 予定 都合 希望 要望 アドバイス 場所 値段 使い方 やり方 本音 お話 落語 ニュース 不満 詳細 評判 ルール 道順 行き方|ヲ:こと|"
                        L"に:~員 ~師 ~士 ~者 @P 誰 駅員 駅員さん 店員 店員さん 先生 親 友達 本人 窓口 受付 AI 詳しい人 経験者 警察 近所の人 みんな 周り 隣の人 人 専門家 管理人 "
                        L"サポート 薬剤師 担当者 事務局|か:@P 先生 人 友達|S:説明会 講演会" },
            { L"効", 1, L"が:~薬 ~剤 鎮痛剤 胃腸薬 睡眠薬 点滴 お灸 鍼 はり治療 日焼け止め 柔軟剤 漂白剤 芳香 塩味 甘み 辛味 山椒 スパイス 裏技 節約術 バネ クッション 薬 痛み止め 風邪薬 頭痛薬 胃薬 漢方 漢方薬 麻酔 注射 ワクチン 湿布 冷房 暖房 エアコン クーラー 洗剤 わさび スパイス にんにく 生姜 "
                        L"しょうが 塩 だし 出汁 ブレーキ 暗示 宣伝 スプレー 殺虫剤 虫よけ 目薬 サプリ コショウ 胡椒 ヒーター 除湿 マッサージ ツボ 香辛料 "
                        L"酸味 からし カイロ 防虫剤 芳香剤 除草剤 温泉 皮肉 抗生物質 消臭剤|"
                        L"に:~痛 ~症 ~病 ~炎 頭痛 腰痛 風邪 肩こり 二日酔い 花粉症 便秘 疲労 疲れ 冷え性 胃もたれ 咳 鼻水 美容 肌荒れ むくみ 筋肉痛 ダイエット 虫歯 ニキビ "
                        L"シミ カビ 水虫 かゆみ 不眠 ストレス 健康 二の腕 腹筋 お腹 体 胃 肝臓|S:飲み薬 塗り薬" },
            { L"利", 1, L"が:鼻 左手 右手 小回り 融通 機転 顔 無理 口 つぶし 見通し 夜目 押さえ 睨み 学割 保証 割引 左 右 応用 自由 わがまま|"
                        L"を:口|で:" } } },
        // 早い (from 速い), 熱い / 暑い / 厚い
        { 4096, L"はや", L'i', nullptr, 0, nullptr, {
            { L"速", 2, L"がを:足 球 ボール 車 電車 新幹線 船 流れ スピード 速度 回転 処理 動作 通信 回線 ネット テンポ リズム ペース 呼吸 脈 心拍数 光 風 音 波 津波 打球 "
                        L"走るの 泳ぐの 歩くの 話すの 反応 計算 読み込み ダウンロード シャッタースピード 起動" },
            { L"早", 2, L"S:刺身 日持ち 消費期限|が:朝 起きるの 寝るの 返事 返信 連絡 対応 帰り 時期 夜 冬 春 夏 秋 日没 結婚 開店 出発 閉店 終わるの 時間 予約 締め切り 到着 出勤 受診 治り "
                        L"理解 気 気づくの 手 上達 回復 配達 発送 入荷 集合 帰るの 来るの 決まるの 夕飯 夕食 朝食 昼 出社 退社 申し込み #本 #分 #時間 #日 #便 #年 #週間 #か月 #足|"
                        L"を:時期 時間 開始 予定 集合 出発 帰り" } } },
        { 4096, L"あつ", L'i', nullptr, 0, nullptr, {
            { L"熱", 2, L"が:~鍋 ~湯 ~茶 ~板 @I 目 喉 のど 足 手のひら 背中 お腹 体 やけど フライ返し 取っ手 蓋 蒸気 湯船 サウナ スマートフォン ケーブル 端末 エアフライヤー トースター 鍋 鉄鍋 フライパン お湯 湯 お風呂 風呂 お茶 コーヒー スープ 油 鉄板 スマホ 携帯 パソコン 本体 充電器 バッテリー エンジン ボンネット 砂浜 砂 "
                        L"アスファルト ドアノブ 金属 やかん ヤカン アイロン レンジ 体 身体 顔 頬 おでこ 耳 目頭 胸 手 首 視線 ハンドル 床 車体 カップ 器 お皿 皿 味噌汁 "
                        L"鉄 思い 気持ち 心 血 息 おしぼり 電球 シャワー 温泉 紅茶 中身 具 ルー シートベルト 便座 額|"
                        L">:お茶 コーヒー スープ お湯 湯 思い 戦い 視線 シャワー うち 鍋 鉄板 飲み物 油 ラーメン 味噌汁 ファン 声援 お風呂 涙 想い 議論 紅茶 まなざし 風呂 おしぼり ご飯|"
                        L"で:お茶 スープ お湯" },
            { L"暑", 2, L"が:今日 明日 昨日 夏 今年 毎日 外 部屋 日中 昼 夜 東京 日 天気 車内 教室 午後 八月 七月 九月 京都 残暑 体育館 店内 蒸し|"
                        L">:日 夏 季節 国 時期 夜 日々 さなか 盛り 地域|S:エアコン 冷房 クーラー 熱中症 真夏 猛暑 汗" },
            { L"厚", 2, L"をが:壁 本 紙 肉 生地 板 布 氷 雲 ガラス 皮 パン トースト ハム チーズ 大根 きゅうり 人参 にんじん 玉ねぎ 化粧 カーテン コート 靴下 毛布 唇 胸板 情 信頼 辞書 "
                        L"冊子 封筒 ステーキ 書類 靴底 底 層 財布|"
                        L">:切 塗 重ね 盛 もてな 御礼 お礼 本 雲 壁 氷 辞書 肉 胸板 唇 信頼 ステーキ コート 冊子 紙 カーテン 封筒 皮" } } },
        // 書く / 描く / 掻く
        { 8192, L"か", L'k', nullptr, 8, nullptr, {
            { L"描", 1, L"をが:成長 心理 心情 日常 人間模様 葛藤 恋模様 青春 友情 世界観 情景 人物像 ~画 ~絵 絵 イラスト 漫画 マンガ 似顔絵 ハート 人物 風景 動物 キャラクター キャラ 背景 曲線 眉 眉毛 アイライン 顔 花 猫 犬 模様 "
                        L"デッサン 水彩画 油絵 スケッチ お絵 デザイン画 星 放物線 弧 4コマ 四コマ 水墨画 肖像画 挿絵 落書き 人の顔 似顔 景色 夢 三角形 絵本|"
                        L"で:絵の具 クレヨン 色鉛筆 水彩 ペンタブ 油絵具 チョーク|に:キャンバス スケッチブック|S:画家 美術 漫画家 絵画教室" },
            { L"書", 1, L"をが:いいところ ところ 長所 短所 良い点 悪い点 反省点 ~文 ~書 ~状 ~届 ~録 字 文字 漢字 名前 手紙 作文 日記 レポート 論文 小説 文章 メモ 住所 記事 コード プログラム ブログ 感想 感想文 歌詞 履歴書 書類 "
                        L"電話番号 宛名 年賀状 メール 原稿 報告書 申込書 遺書 台本 脚本 詩 本 始末書 サイン 志望動機 理由 日付 紹介状 連絡先 領収書 口コミ "
                        L"レビュー 願書 経歴 一言 答え ひらがな カタカナ 数字 英語 スペル 議事録 企画書 礼状 お礼状 文 内容 要点 予定 目標 意見 値段 "
                        L"注意書き 退職届 契約書 欄 用件 番号 質問|ヲ:こと|"
                        L"に:~帳 ~欄 ~書 紙 ノート 手帳 黒板 ホワイトボード 説明書 マニュアル 看板 裏 表 欄 カレンダー ラベル 本 記事 案内 貼り紙 張り紙 ページ 封筒 履歴書 "
                        L"書類 問診票 手紙 ブログ メール 注意書き 契約書 規約 宛名 箱 レシピ サイト 用紙|"
                        L"で:ボールペン 鉛筆 シャーペン 万年筆 筆 マジック 英語 ひらがな カタカナ ペン 日本語 手書き パソコン 縦書き 横書き|S:鉛筆 ボールペン シャーペン インク 原稿用紙" },
            { L"", 0, L"をが:汗 いびき 恥 あぐら べそ 寝汗 大汗 赤っ恥 冷や汗 べそ 裏|S:かゆく かゆい 蚊に刺され" } } },
        // 弾く / 引く
        { 8192, L"ひ", L'k', nullptr, 0, nullptr, {
            { L"弾", 1, L"をが:~曲 一曲 連弾 ソロ 和音 マンドリン 大正琴 電子オルガン 校歌 主旋律 ピアノ ギター バイオリン ヴァイオリン 曲 楽譜 チェロ ベース エレキ エレキギター 琴 三味線 ウクレレ 鍵盤 オルガン エレクトーン 伴奏 "
                        L"ショパン モーツァルト ベートーベン バッハ ソナタ 練習曲 キーボード ハープ コード ビオラ 前奏 メロディー 電子ピアノ|"
                        L"で:ピアノ ギター 両手 鍵盤|S:ピアノ ギター バイオリン 発表会 演奏 楽譜 伴奏 弾き語り" },
            { L"引", 1, L"をが:線 辞書 くじ おみくじ 手 綱 カーテン 椅子 いす 税金 風邪 熱 電話 水 ガス 数 人目 注意 気 荷台 リヤカー カード トランプ 同情 関心 #円 "
                        L"興味 幕 身 目 値段 血 潮 アンダーライン 蛍光ペン 袖 袋 カート 傷 ドア 取っ手 レバー クジ 弓 引き金 汗 痛み 腫れ 例|"
                        L"か:給料 給与 全体 #|S:くじ 抽選 天引き 割引" } } },
        // 拭く / 吹く
        { 8192, L"ふ", L'k', nullptr, 0, L"服:2 副:2 福:2", {
            { L"拭", 1, L"をが:シンク 洗面台 換気扇 冷蔵庫 棚 靴底 自転車 ベランダ 網戸 サドル 椅子 ドアノブ スマホ パソコン 汁 血 油 油汚れ 床 テーブル 窓 机 汗 涙 手 体 身体 顔 鏡 皿 お皿 食器 眼鏡 メガネ 口 お尻 尻 雑巾 タオル 水 汚れ 画面 ガラス 車 台所 レンズ 靴 黒板 "
                        L"廊下 足 指紋 キッチン レンジ コンロ ほこり 便座 よだれ 鼻水 髪 水滴 カウンター|"
                        L"で:雑巾 ぞうきん タオル 布巾 ふきん ティッシュ ハンカチ 布 ウェットティッシュ 濡れタオル ペーパータオル キッチンペーパー モップ から拭き "
                        L"アルコール クロス 袖 乾いた布|S:雑巾 ぞうきん タオル 布巾 ふきん ティッシュ ハンカチ ウェットティッシュ こぼし こぼれ" },
            { L"吹", 1, L"をが:笛 リコーダー トランペット ハーモニカ 鍵盤ハーモニカ ピアニカ 風 フルート 口笛 ラッパ サックス 尺八 クラリネット オカリナ ほら 法螺 "
                        L"シャボン玉 泡 火 芽 ホイッスル 潮 トロンボーン ホルン チューバ オーボエ 木枯らし 春一番 そよ風 北風 強風 粉 ろうそく 灰 木管楽器|"
                        L"S:風 吹奏楽 リコーダー トランペット ハーモニカ フルート 演奏 楽器" } } },
        // 替える / 変える
        { 4, L"かえ", L'1', nullptr, 0, nullptr, {
            { L"替", 1, L"をが:電球 電池 タイヤ オイル おむつ オムツ シーツ 蛍光灯 カートリッジ フィルター パッキン 畳 障子 弦 歯ブラシ 芯 替え芯 刃 包帯 ガーゼ 千円札 一万円札 五千円札 お札 札 小銭 硬貨 現金 "
                        L"水槽の水 枕カバー 布団カバー コンタクト コンタクトレンズ トイレットペーパー ゴミ袋 バッテリー 花瓶の水|に:千円札 小銭 百円玉 十円玉 現金 硬貨" },
            { L"変", 1, L"をが:髪型 色 名前 住所 予定 日程 時間 場所 気分 話題 考え 設定 パスワード プラン 会社 機種 メニュー 方法 態度 表情 性格 順番 デザイン 方針 計画 進路 目標 角度 向き 位置 声 味 味付け "
                        L"曜日 シフト 予約 担当 条件 ルール 生活 習慣 人生 世界 未来 運命 意見 見方 視点 言い方 呼び方 書き方 やり方 形 姿 顔色 話 テーマ 背景 壁紙 アイコン 口座 名義 コース 行き先 目的地 スマホ 携帯 仕事 職場" } } },
        // 務める / 勤める / 努める
        { 16384, L"つとめ", L'1', nullptr, 0, nullptr, {
            { L"務", 2, L"をが:役割 役 任務 大役 司会 主役 幹事 代表 委員 議長 主将 キャプテン 監督 通訳 理事 ~役 ~長" },
            { L"勤", 2, L"に:会社 銀行 役所 市役所 病院 学校 工場 企業 商社 ホテル 店 職場 出版社 ~社 ~局 ~所 ~院|で:会社 銀行 病院 工場|を:#年" },
            { L"努", 2, L"に:解決 改善 向上 節約 回復 発展 普及 削減 防止 拡大 維持 確保 早期発見 省エネ 冷静 ~化" } } },
        // 溶く / 解く, 溶ける / 解ける
        { 8192, L"と", L'k', nullptr, 0, nullptr, {
            { L"溶", 1, L"をが:みそ 味噌 卵 片栗粉 小麦粉 粉 絵の具 ルー カレールー 洗剤 砂糖 ココア 粉ミルク 薄力粉 ~粉|で:水 お湯 だし 出汁 だし汁 牛乳" },
            { L"解", 1, L"をが:問題 誤解 謎 緊張 クイズ 荷物 ひも 紐 靴ひも 帯 契約 暗号 方程式 魔法 警戒 パズル 数式 宿題 事件 呪い ~題 ~式" } } },
        { 8192, L"とけ", L'1', nullptr, 0, nullptr, {
            { L"溶", 1, L"が:雪 氷 アイス アイスクリーム バター 砂糖 チョコ チョコレート 飴 ろう 粉 塩 マシュマロ チーズ 洗剤 ルー 氷河 流氷 ソフトクリーム かき氷 絵の具 金属 鉄 ~粉|に:水 お湯 スープ" },
            { L"解", 1, L"がを:問題 謎 誤解 緊張 疑い 魔法 呪い ひも 紐 靴ひも 催眠術 暗号 パズル クイズ 警戒 ~題 ~式|S:ヒント 問題 クイズ 謎 パズル 宿題 方程式" } } },
        // 超える / 越える
        { 16384, L"こえ", L'1', nullptr, 0, nullptr, {
            { L"超", 1, L"をが:予想 限界 基準 能力 制限 定員 想像 平均 許容 予算 上限 目標 常識 年収の壁 #人 #円 #度 #時間 #% #％ #キロ #歳 #年 #個 #件 #メートル #割 #倍 #トン #万 #億 ~額 ~値 ~量" },
            { L"越", 1, L"をが:山 峠 国境 川 塀 柵 冬 県境 海 丘 垣根 国境線 砂漠 フェンス" } } },
        // 詰める / 積める, 摘む / 積む
        { 32768, L"つめ", L'1', nullptr, 0, nullptr, {
            { L"詰", 1, L"を:荷物|に:スーツケース 鞄 かばん カバン バッグ リュック 箱 段ボール ダンボール 弁当箱 お弁当箱 袋 瓶 容器 冷蔵庫 タッパー キャリーケース 重箱 カプセル 隙間 クーラーボックス 保存容器 紙袋|"
                        L"をが:距離 間隔 席 間 綿 弁当 お弁当 おかず 丈 裾 袖 息 荷物 予定 内容 話 条件 日程 ご飯 おせち 着替え 服|S:旅行 スーツケース リュック 荷造り 引っ越し しわ 隙間" },
            { L"積", 1, L"に:車 トラック 荷台 車内 後部座席 船 台車 軽トラ ワゴン|をが:経験 石" } } },
        { 32768, L"つ", L'm', nullptr, 0, nullptr, {
            { L"摘", 1, L"をが:花 お花 茶 お茶 茶葉 いちご イチゴ 苺 よもぎ ヨモギ 野草 草 芽 新芽 ハーブ 葉 葉っぱ ミント バジル ブルーベリー クローバー つくし 山菜 野の花 木の実 たんぽぽ わらび ラベンダー" },
            { L"積", 1, L"をが:経験 荷物 石 雪 善行 研鑽 練習 実績 徳 金 本 箱 段ボール 土のう レンガ ブロック 薪 キャリア 修行 トレーニング 頭金 荷 積み木|に:車 トラック 荷台 軽トラ 船" } } },
        // 泊まる / 止まる
        { 16384, L"とま", L'r', nullptr, 0, nullptr, {
            { L"泊", 1, L"に:客室 合宿所 研修所 病室 沖縄 北海道 箱根 熱海 京都 リゾート ヴィラ グランピング ユースホステル カプセル 祖父母の家 彼の家 彼女の家 親戚の家 海外 家 お家 おうち うち 実家 宅 お宅 部屋 個室 宿 ホテル 旅館 民宿 温泉 ところ 所 別荘 カプセルホテル ネットカフェ キャンプ場 ロッジ ペンション "
                        L"コテージ 寮 ゲストハウス 民泊 ビジネスホテル 祖母の家 友達の家 山小屋 テント 大部屋 和室 洋室 スイートルーム 温泉宿 #泊 最上階|"
                        L"で:#泊 #人 素泊まり 友達 家族|S:宿 ホテル 旅館 一泊 二泊 三泊 チェックイン 終電 夜遅 朝食付き 素泊まり 一晩 民宿 お泊まり "
                        L"夜行 観光 修学旅行 温泉|が:友達 孫 客 お客さん 親戚 両親|>:宿 ホテル 旅館 部屋 場所 ところ 所" },
            { L"止", 1, L"が:~機 ~線 電車 バス 車 時計 血 涙 笑い 咳 せき 雨 水 機械 エンジン エレベーター 動き 成長 息 心臓 ガス 電気 工場 生産 足 手 会話 しゃっくり 震え "
                        L"鼻血 鼻水 出血 食欲 洗濯機 エスカレーター 画面 音 通知 風 よだれ 新幹線 特急 電話 パソコン 話 時間 思考 ペン 鳥 蝶 虫 タクシー 救急車 "
                        L"トラック 列車 急行 快速 水道 サーバー システム 配達|"
                        L"に:信号 交差点 停留所 駅 バス停 路肩 前 目 枝 木 肩|で:信号 交差点 停留所 駅 バス停 踏切 路肩 赤信号 一時停止 停電 途中 #階|"
                        L"S:赤信号 一時停止 停留所 故障 渋滞" } } },
        // 送る / 贈る
        { 16384, L"おく", L'r', nullptr, 0, nullptr, {
            { L"贈", 2, L"を:花 花束 プレゼント 記念品 ネクタイ ギフト お祝い お祝いの品 言葉 祝辞 指輪 ご祝儀 感謝状 賞 贈り物 品 カーネーション バラ 胡蝶蘭 商品券 "
                        L"食器セット マフラー アクセサリー ネックレス 時計 腕時計 お酒 ワイン|"
                        L"*:誕生日 記念日 結婚祝い 出産祝い 母の日 父の日 お祝い 還暦 退職祝い 卒業祝い 内祝い バレンタイン プレゼント ギフト 敬老の日 新築祝い" },
            { L"送", 2, L"を:~状 ~書 ~便 小物 書留 速報 記録 サンプル品 資料一式 音声 アンケート 納品書 契約書 申請書 応募書類 履歴 原本 粗品 救援物資 物資 荷物 メール 資料 写真 書類 データ ファイル 手紙 メッセージ 返信 請求書 見積書 見積もり お金 仕送り LINE スタンプ 画像 動画 サンプル 合図 "
                        L"現金 宅配便 信号 リンク URL 案内 履歴書 日々 生活 人生 毎日 青春 声援 お歳暮 お中元 年賀状 暑中見舞い はがき ハガキ 小包 段ボール 米 "
                        L"野菜 果物 りんご みかん 切手 電波 視線 エール 学生生活 原稿 申込書 返事 荷 礼状 招待状|"
                        L"に:駅 家 実家 空港 住所 アドレス 自宅 会社 宛先|S:メール 添付 宅配 郵送 配送 宅急便 発送" } } },
        { 16384, L"おくれ", L'1', nullptr, 0, nullptr, {
            { L"遅", 2, L"がに:電車 バス 新幹線 飛行機 時計 工事 開始 発送 到着 返事 連絡 支払い 発達 成長 配達 開花 進行 準備 学校 会社 待ち合わせ 約束 授業 締め切り "
                        L"時間 集合 会議 式 仕事 試験 面接 流行 出発 作業 予定 対応 納期 納品 入荷 開店 便 列車 地下鉄 集合時間 約束の時間 #分 #時間 #日 "
                        L"梅雨入り 桜の開花 復旧 発売 出勤|S:渋滞 寝坊 事故 道が混 遅延 #分|をが:#分 #時間 #日" },
            { L"送", 2, L"がを:メール ファイル 写真 動画 データ 荷物 メッセージ 添付ファイル 画像 LINE 資料 FAX ファックス 冷凍 ゆうパック 宅配便 手紙 書類|"
                        L"S:容量 サイズ 添付 圏外 送信 宛先 アドレス 文字数 メール|で:メール 宅急便 宅配便 LINE FAX 郵便 冷凍 #円" } } },
        // 勧める / 進める
        { 16384, L"すすめ", L'1', nullptr, 0, nullptr, {
            { L"勧", 2, L"をが:日傘 マスク 検査入院 乗り換え 早寝 水分補給 食事療法 休職 休暇 学校見学 体験 体験入学 登録 申請 献血 相談 通院 引っ越し 辞職 自首 入院 受診 検査 手術 運動 購入 加入 入会 休養 見直し 転職 利用 参加 禁煙 ダイエット 補聴器 お茶 お酒 酒 食事 本 保険 商品 店 お店 化粧品 結婚 "
                        L"見合い お見合い 進学 留学 サプリ 薬 治療 引っ越し 節約 貯金 投資 ヨガ ウォーキング 再検査 精密検査 予防接種 早期 健診 検診 契約 病院 映画 "
                        L"散歩 席 座布団 試着 就職 同居 免許返納 返納 介護サービス リハビリ 杖 眼鏡 コース プラン 料理 ワイン "
                        L"@P|に:@P|S:おすすめ お勧め|>:店 お店 商品 本 映画 病院 薬 理由" },
            { L"進", 2, L"を:~化 ~業 準備 計画 作業 話 仕事 手続き 工事 交渉 開発 研究 議論 会議 プロジェクト 検討 勉強 駒 時計 針 制作 製作 作成 企画 改革 歩 足 商談 授業 "
                        L"手順 改善 調査 導入 解体 支度 宿題 課題 予習 話し合い 進行 段取り 物事 案件 業務 打ち合わせ 縁談 引き継ぎ 片付け 片づけ 荷造り 車 "
                        L"電子化 効率化 デジタル化 対策 計画的 取り組み 整備 設計 審査 分析 移行 復旧 治療 リハビリ ストーリー 物語 ページ|ヲ:こと|"
                        L"が:準備 計画 作業 工事 開発 研究 検討 調査 話 手続き|"
                        L"+:どんどん 着々と 順調に 並行して 計画的に 前に 先に 一歩|に:前 先 次 計画的 順調 慎重 円滑" } } },
        // 飛ぶ / 跳ぶ
        { 16384, L"と", L'b', nullptr, 0, nullptr, {
            { L"跳", 1, L"をが:縄 なわとび 縄跳び 跳び箱 とび箱 二重跳び 大縄 ハードル|S:縄跳び なわとび 跳び箱 とび箱 幅跳び 高跳び 三段跳び 二重跳び ハードル 走り幅跳び "
                        L"ジャンプ トランポリン 大縄 助走 踏み切り" },
            { L"飛", 1, L"がを:鳥 飛行機 虫 ヘリ ヘリコプター ドローン 蜂 ハチ 紙 帽子 ボール 火花 花粉 記憶 ヒューズ 話 洗濯物 蝶 種 データ 空 ハエ 蚊 砂 傘 雪 "
                        L"気球 凧 ロケット 選手 予約 ツバメ カモメ シャボン玉 首 声 ヤジ 質問 デマ 噂 しぶき 唾 つば 水 油 葉 チラシ 屋根 看板|に:空 海外 北海道 "
                        L"沖縄 東京 現地 ハワイ" } } },
        // 別れる / 分かれる
        { 16384, L"わかれ", L'1', nullptr, 0, nullptr, {
            { L"別", 2, L"と:@P 彼 彼女 彼氏 恋人 妻 夫 元彼 友達 家族 旦那 元カレ 元カノ 主人|で:駅 駅前 改札 空港 交差点|"
                        L"S:涙 寂しく 悲しく 未練 独り身 離婚 恋愛 失恋 付き合 復縁 恋人 彼氏 彼女 元カレ 元カノ 元彼 浮気 喧嘩 けんか 交際|>:ほうがいい 方がいい ほうが良い 理由 後 原因 相手 妻 夫 彼 彼女" },
            { L"分", 1, L"がは:意見 道 賛否 評価 好み 判断 解釈 クラス 班 チーム 系統 担当 川 枝 色 明暗 見解 種類 議論 答え 派閥 階層 予想 対応|"
                        L"に:グループ 班 チーム 組 二手 二つ 三つ 四つ ふたつ みっつ つ 部屋 #人 #人ずつ #組 #班 #チーム #種類 #つ #グループ #クラス 種類 タイプ 派 "
                        L"赤と白 左右 段階 クラス 紅白 部 章 男女 前後半 前半と後半 ブロック エリア 層 二組 二班 東西 枝|で:賛否 意見|S:賛否 グループ 班 分岐" } } },
        // 押さえる / 抑える
        { 16384, L"おさえ", L'1', nullptr, 0, nullptr, {
            { L"押", 1, L"を:材料 食材 席 部屋 会場 会議室 ホテル 日程 予定 スケジュール スタジオ チケット 便 ポイント 要点 ツボ 傷口 傷 紙 端 ふた 蓋 ドア 頭 お腹 おなか 胸 鼻 口 "
                        L"耳 目 帽子 裾 スカート 手 足 腕 肩 体 扉 証拠 弱点 急所 基本 店 個室 宿 日時 場所 枠 バス 新幹線 飛行機 体育館 コート 練習場 要所 根元 "
                        L"生地 布 定規 板 ボタン 止血点 患部 鼻血 コツ 風船 本 カーテン 日にち|"
                        L"で:手 左手 右手 指 指先 ガーゼ 両手 片手 ハンカチ 足 重し 肘 クリップ タオル ティッシュ テープ 磁石 文鎮|"
                        L"か:上 #時|S:つまんで 止血 鼻血 絆創膏 ずれないように 動かないように 飛ばないように 倒れないように 圧迫 予約 会議室 個室 会場 日程 ホテル 幹事 忘年会 新年会 歓迎会 送別会 打ち上げ 宴会|+:しっかり|に:前日 早め 事前 仮" },
            { L"抑", 2, L"を:~費 ~額 ~率 ~量 送料 手数料 使用料 保険料 入場料 電気料金 水道代 ガス代 食事代 飲み代 バス代 タクシー代 宿泊代 ガソリン代 費用 コスト 出費 価格 感情 怒り 食欲 症状 熱 痛み 感染 被害 失点 支出 電気代 声 笑い 値段 気持ち ペース 速度 甘さ 塩分 カロリー 糖分 湿気 "
                        L"リスク 伸び 増加 上昇 スピード 光熱費 食費 家賃 予算 衝動 欲望 涙 炎症 発作 咳 かゆみ 味 香り 音 音量 匂い 臭い ニオイ 汗 物価 興奮 不安 "
                        L"進行 発生 打線 相手打線 相手 反発 インフレ 需要 消費 しゃっくり 血圧 血糖値 数 人数 量 摂取量 皮脂 テカリ 広がり 拡大 交通費 送料 経費 "
                        L"人件費 初期費用 油|"
                        L"に:#円 最小限 最低限 以内 以下 #点|S:節約 家計 予算" } } },
        // 現れる / 表れる
        { 32768, L"あらわれ", L'1', nullptr, 0, nullptr, {
            { L"現", 3, L"が:@P @A 姿 人影 幽霊 お化け 犯人 敵 客 主役 ゴキブリ クマ 熊 イノシシ 月 太陽 船 島 ヒーロー 本人 影 彼 彼女 誰も 怪獣 新人 ライバル|S:約束 待ち合わせ 待って 突然" },
            { L"表", 3, L"が:感情 気持ち 努力 成果 結果 性格 本音 疲れ 態度 特徴 人柄 個性 年齢 差 違い 傾向 思い 喜び 不安 怒り|"
                        L"に:顔 態度 表情 言葉 文章 作品 数字 結果 成績 字 声 行動 文字" } } },
        // 冷める / 覚める, 冷ます / 覚ます
        { 32768, L"さめ", L'1', nullptr, 0, nullptr, {
            { L"覚", 1, L"がか:目 夢 眠気 酔い 麻酔 眠り 昼寝|S:目が 夢から" },
            { L"", 0, L"が:色 色合い 色味 染めた色" },
            { L"冷", 1, L"がを:スープ お茶 風呂 お風呂 ご飯 ごはん 料理 お湯 湯 コーヒー 弁当 お弁当 熱 粗熱 鍋 味噌汁 おかず ラーメン ピザ 気持ち 愛 恋 空気 関係 ミルク "
                        L"汁 煮物 カイロ ブーム 熱意 頭 夕飯 晩ごはん 生地 おでん うどん 紅茶 ココア たこ焼き おにぎり 夫婦仲|"
                        L"S:温め 熱いうち 電子レンジ レンジ 猫舌" } } },
        { 32768, L"さま", L's', nullptr, 0, nullptr, {
            { L"覚", 1, L"を:目 眠気 酔い 夢|が:目|で:コーヒー 朝日|S:目を 眠気 酔い 寝坊" },
            { L"冷", 1, L"をが:スープ お茶 風呂 お風呂 ご飯 ごはん 料理 お湯 湯 コーヒー 弁当 お弁当 熱 粗熱 あら熱 鍋 体 味噌汁 おかず ミルク 汁 煮物 頭 夕飯 生地 紅茶 "
                        L"ジャム ゼリー プリン ケーキ クッキー シロップ カレー ほとぼり|で:うちわ 扇風機 常温 室温 冷蔵庫 氷水 流水 水|"
                        L"S:熱い 熱すぎ 熱くて 熱々 湯気 崩れる 粗熱 冷蔵庫 粗熱 常温 煮 茹で ゆで 焼い 沸騰 火を止め 火傷 やけど 猫舌 オーブン うちわ 炊い 型から 鍋 味がしみ 味が染み 冷やし 混ぜ" } } },
    };
    return g;
}

struct Words {
    std::unordered_map<std::wstring, uint16_t> m;
    size_t maxLen = 1;
    uint32_t clsWo = 0, clsWos = 0, clsGa = 0, clsNi = 0, clsDe = 0, clsTo = 0, clsKara = 0;
    std::vector<std::wstring> next, adv, cue, strong, veto;
};

inline Words ParseEvidence(const wchar_t* ev) {
    Words w;
    std::wstring_view s(ev);
    size_t a = 0;
    while (a <= s.size()) {
        size_t e = s.find(L'|', a);
        if (e == std::wstring_view::npos) e = s.size();
        std::wstring_view sec = s.substr(a, e - a);
        a = e + 1;
        const size_t c = sec.find(L':');
        if (c == std::wstring_view::npos) continue;
        uint16_t roles = 0;
        std::vector<std::wstring>* list = nullptr;
        for (wchar_t r : sec.substr(0, c)) {
            switch (r) {
            case L'を': roles |= WO; break;
            case L'ヲ': roles |= WOS; break;
            case L'が': case L'は': roles |= GA; break;
            case L'に': roles |= NI; break;
            case L'で': roles |= DE; break;
            case L'と': roles |= TO; break;
            case L'か': roles |= KARA; break;
            case L'>': list = &w.next; break;
            case L'+': list = &w.adv; break;
            case L'*': list = &w.cue; break;
            case L'S': list = &w.strong; break;
            case L'!': list = &w.veto; break;
            default: break;
            }
        }
        std::wstring_view ws = sec.substr(c + 1);
        size_t p = 0;
        while (p < ws.size()) {
            size_t q = ws.find(L' ', p);
            if (q == std::wstring_view::npos) q = ws.size();
            if (q > p) {
                std::wstring word(ws.substr(p, q - p));
                if (list) list->push_back(word);
                else if (word[0] == L'@' && word.size() == 2) {
                    uint32_t cl = 0;
                    switch (word[1]) {
                    case L'P': cl = P; break;
                    case L'A': cl = A; break;
                    case L'C': cl = C; break;
                    case L'F': cl = F; break;
                    case L'I': cl = I; break;
                    case L'L': cl = L; break;
                    case L'M': cl = M; break;
                    case L'T': cl = T; break;
                    default: break;
                    }
                    if (roles & WO) w.clsWo |= cl;
                    if (roles & WOS) w.clsWos |= cl;
                    if (roles & GA) w.clsGa |= cl;
                    if (roles & NI) w.clsNi |= cl;
                    if (roles & DE) w.clsDe |= cl;
                    if (roles & TO) w.clsTo |= cl;
                    if (roles & KARA) w.clsKara |= cl;
                } else {
                    const bool suf = word[0] == L'~' && word.size() > 1;
                    if (suf) word.erase(0, 1);
                    w.m[word] |= (uint16_t)(roles | (suf ? SUF : 0));
                    if (word.size() > w.maxLen) w.maxLen = word.size();
                }
            }
            p = q + 1;
        }
    }
    return w;
}

struct Group { const GroupDef* d; std::vector<Words> w; std::vector<std::wstring> forms; std::vector<std::pair<std::wstring, int>> extra; };

inline const std::vector<Group>& ParsedGroups() {
    static const std::vector<Group> v = [] {
        std::vector<Group> out;
        for (const GroupDef& d : Groups1210()) {
            Group g;
            g.d = &d;
            for (const SenseDef& s : d.s) { if (!s.ev) break; g.w.push_back(ParseEvidence(s.ev)); }
            auto split = [](const wchar_t* t, std::vector<std::wstring>& o) {
                if (!t) return;
                std::wstring_view s(t);
                size_t p = 0;
                while (p < s.size()) {
                    size_t q = s.find(L' ', p);
                    if (q == std::wstring_view::npos) q = s.size();
                    if (q > p) o.emplace_back(s.substr(p, q - p));
                    p = q + 1;
                }
            };
            split(d.forms, g.forms);
            std::vector<std::wstring> ex;
            split(d.extra, ex);
            for (const std::wstring& x : ex) {
                const size_t c = x.find(L':');
                if (c != std::wstring::npos) g.extra.emplace_back(x.substr(0, c), x[c + 1] - L'0');
            }
            out.push_back(std::move(g));
        }
        return out;
    }();
    return v;
}

inline bool IsPart(wchar_t c) { return std::wstring_view(L"のはがをにでともへやか").find(c) != std::wstring_view::npos; }

// `b` (the text before a particle) ends with a noun of `w` for one of `roles` (a one-character word only on its own).
inline bool NounMatch(const Words& w, const std::wstring& b, uint16_t roles) {
    for (size_t len = b.size() < w.maxLen ? b.size() : w.maxLen; len >= 1; --len) {
        const size_t st = b.size() - len;
        auto it = w.m.find(b.substr(st));
        if (it == w.m.end() || !(it->second & roles)) continue;
        if (st > 0) {
            const wchar_t pc = b[st - 1];
            if (len == 1 && !(it->second & SUF) && (IsK(pc) || IsKt(pc)) && std::wstring_view(L"今両片毎各全").find(pc) == std::wstring_view::npos) continue;
            if (IsH(b[st]) && IsH(pc) && !IsPart(pc) && std::wstring_view(L"たるいな").find(pc) == std::wstring_view::npos) continue;
            if (len < 3 && IsKt(b[st]) && IsKt(pc)) continue; // (a short Katakana word only on its own: not フライパン)
        }
        return true;
    }
    // a numeral + a counter (#円)
    size_t st = b.size();
    while (st > 0 && !IsNumCh(b[st - 1])) --st;
    if (st > 0 && b.size() - st <= 4 && b.size() > st) {
        auto it = w.m.find(L"#" + b.substr(st));
        if (it != w.m.end() && (it->second & roles)) return true;
        // 万 / 億 / 対 belong to the numeral for some counters (三万円, 二対一)
        size_t q = st;
        while (q > 0 && (IsNumCh(b[q - 1]) || b[q - 1] == L'億' || b[q - 1] == L'兆')) --q;
        for (size_t x = q; x < st; ++x) {
            auto i2 = w.m.find(L"#" + b.substr(x));
            if (i2 != w.m.end() && (i2->second & roles)) return true;
        }
    }
    // 二対一: "#対一"
    if (b.size() >= 3 && b[b.size() - 2] == L'対' && IsNumCh(b[b.size() - 3])) {
        auto it = w.m.find(L"#" + b.substr(b.size() - 2));
        if (it != w.m.end() && (it->second & roles)) return true;
    }
    uint32_t cl = 0;
    if (roles & WO) cl |= w.clsWo;
    if (roles & WOS) cl |= w.clsWos;
    if (roles & GA) cl |= w.clsGa;
    if (roles & NI) cl |= w.clsNi;
    if (roles & DE) cl |= w.clsDe;
    if (roles & TO) cl |= w.clsTo;
    if (roles & KARA) cl |= w.clsKara;
    return cl && (ClassOfEnd(b) & cl);
}

// `text` contains `word` (a one-character Kanji word only on its own, Katakana not inside a longer Katakana word,
// Hiragana only from a boundary). A word starting with # is a numeral + the rest.
inline bool HasWord(const std::wstring& text, const std::wstring& word) {
    if (word.empty()) return false;
    const bool num = word[0] == L'#';
    const std::wstring w = num ? word.substr(1) : word;
    for (size_t p = text.find(w); p != std::wstring::npos; p = text.find(w, p + 1)) {
        const wchar_t b = p > 0 ? text[p - 1] : 0, a = p + w.size() < text.size() ? text[p + w.size()] : 0;
        if (num) { if (b && IsNumCh(b)) return true; continue; }
        if (w.size() == 1 && IsK(w[0]) && ((b && (IsK(b) || IsKt(b))) || (a && (IsK(a) || IsKt(a))))) continue;
        if (w.size() < 3 && IsKt(w[0]) && b && IsKt(b)) continue;
        if (IsKt(w.back()) && a && IsKt(a)) continue;
        if (IsH(w[0]) && b && IsH(b) && !IsPart(b) && std::wstring_view(L"たるいて").find(b) == std::wstring_view::npos) continue;
        return true;
    }
    return false;
}

inline bool HasAnyWord(const std::wstring& text, std::initializer_list<const wchar_t*> l) {
    for (auto x : l) if (HasWord(text, x)) return true;
    return false;
}

// One clause (or a part of it) before the verb.
struct Chunk {
    enum Kind { ARG, BARE, ADVB, QTY, PRED, ATTR, GEN, OTHER } kind = OTHER;
    std::wstring noun; // the text before the particle
    std::wstring part; // を が は も に で と から まで の "" ...
    std::wstring s;    // the whole text
    bool comma = false;
};

inline bool AdvWord(const std::wstring& s) {
    static const std::unordered_map<std::wstring, int> m = [] {
        std::unordered_map<std::wstring, int> x;
        std::wstring_view l =
            L"もう まだ また ぜひ 是非 少し すこし 全然 やっと 無事 無事に 一度 一度も 一回 一回も 結局 よく すぐ すぐに 今 いま ずっと 全部 絶対 絶対に 本当に つい "
            L"たっぷり しばらく とりあえず できれば なるべく だいたい 大体 きっと すでに 既に ついに いつでも いつも 遠慮なく 気軽に なんとか 何とか 一旦 いったん あと "
            L"さっき 今日 明日 昨日 今日は 明日は 昨日は あした きのう きょう 今朝 今夜 昨夜 今晩 急に 突然 自分で 一人で みんなで 一緒に ちゃんと きちんと しっかり "
            L"ちょっと なかなか ようやく すんなり まもなく 間もなく 無理に 早めに 実際に 必ず かならず 常に 先に どれくらい どのくらい だんだん どんどん そろそろ もっと "
            L"ずいぶん とても すごく かなり けっこう 結構 いっぱい たくさん 何度も 何回も きれいに 上手に 丁寧に 簡単に 静かに 元気に 楽に 別々に 特に 確かに 適当に "
            L"大事に 大切に 安全に ゆっくり はっきり その場で ここで そこで あそこで 途中で 後で あとで たまに ときどき 時々 たまたま 偶然 ばったり ひさしぶりに 久しぶりに "
            L"最近 最後に 最初に 初めて はじめて 夜中に 朝から 一日中 本格的に 自然に 直接 ほとんど まったく 全く 別に 同時に 次々と 次々に 一斉に もともと 元々 実は "
            L"たぶん 多分 やっぱり やはり けさ 毎日 毎朝 毎晩 毎週 毎月 毎年 今週 先週 来週 今月 先月 来月 去年 今年 来年 いちばん 一番 わざわざ さらに 更に ほぼ "
            L"勝手に 自動的に 完全に 一気に 徐々に 素直に 正直に 真剣に 慎重に 余計に 非常に 大幅に 正確に 適切に 無理やり 強引に 必死に 大量に 頻繁に 早急に 至急 早々に 新たに 互いに お互いに 交互に "
            L"代わりに 普通に 本気で 全力で 夢中で 余裕で 平気で あとから 後から こっそり そっと そのまま そんなに あまり あんまり めったに 滅多に 意外と 意外に 思い切って 念のため 念のために おとなしく 仕方なく うっかり 楽しく";
        size_t p = 0;
        while (p < l.size()) {
            size_t q = l.find(L' ', p);
            if (q == std::wstring_view::npos) q = l.size();
            if (q > p) x[std::wstring(l.substr(p, q - p))] = 1;
            p = q + 1;
        }
        return x;
    }();
    return m.count(s) != 0 || (s.size() > 2 && s.compare(s.size() - 2, 2, L"的に") == 0);
}

// The く of an adjective (強く, 大きく, 楽しく), not a verb in く (行く, 書く).
inline bool AdjKu(const std::wstring& s) {
    if (s.size() < 2 || s.back() != L'く') return false;
    const wchar_t c = s[s.size() - 2];
    if (IsH(c)) return std::wstring_view(L"しきさなかるごたよい").find(c) != std::wstring_view::npos;
    return std::wstring_view(L"早速強弱高低長短遠近深浅広狭重軽暑寒熱冷新古若暗厚薄細太濃甘辛苦良悪多遅硬固堅柔白黒赤青痛眠怖鋭鈍丸緩荒臭偉").find(c) !=
           std::wstring_view::npos;
}

inline bool IsCounterText(const std::wstring& s) { // 二十匹, 三時間, 一杯, 何回
    size_t k = 0;
    while (k < s.size() && !IsNumCh(s[k])) ++k;
    if (k != 0) return false;
    while (k < s.size() && IsNumCh(s[k])) ++k;
    if (k == 0 || k >= s.size()) return false;
    const std::wstring r = s.substr(k);
    if (r.size() > 5) return false;
    static constexpr std::wstring_view kC[] = {L"匹", L"枚", L"個", L"本", L"人", L"回", L"度", L"杯", L"冊", L"台", L"時間", L"日", L"週間", L"か月", L"ヶ月",
        L"カ月", L"年", L"分", L"秒", L"つ", L"羽", L"頭", L"着", L"足", L"軒", L"件", L"皿", L"袋", L"箱", L"泊", L"円", L"万円", L"千円", L"キロ", L"メートル",
        L"センチ", L"歳", L"点", L"曲", L"試合", L"行", L"ページ", L"巻", L"種類", L"割", L"倍", L"対一", L"対二", L"対三", L"対〇", L"勝", L"敗", L"連勝"};
    for (auto c : kC) {
        if (r.compare(0, c.size(), c) != 0) continue;
        const std::wstring_view t = std::wstring_view(r).substr(c.size());
        if (t.empty() || t == L"も" || t == L"は" || t == L"ほど" || t == L"くらい" || t == L"ぐらい" || t == L"以上" || t == L"以内" || t == L"だけ" ||
            t == L"ずつ" || t == L"ぶり" || t == L"ぶりに" || t == L"近く" || t == L"間" || t == L"前" || t == L"後")
            return true;
    }
    return false;
}

inline Chunk MakeChunk(std::wstring s, const std::wstring& before) {
    Chunk c;
    while (!s.empty() && (s.back() == L'、' || s.back() == L'，' || s.back() == L',' || s.back() == L'。')) { s.pop_back(); c.comma = true; }
    c.s = s;
    if (s.empty()) { c.kind = Chunk::OTHER; return c; }
    if (AdvWord(s) || AdjKu(s)) { c.kind = Chunk::ADVB; return c; }
    if (IsCounterText(s)) { c.kind = Chunk::QTY; c.noun = before + s; return c; }
    auto ew = [&](std::wstring_view e) { return EndsWith(s, e); };
    const wchar_t last = s.back();
    const wchar_t prev = s.size() >= 2 ? s[s.size() - 2] : 0;
    // te-forms and other clause ends
    if (last == L'て' && s.size() >= 2) { c.kind = Chunk::PRED; return c; }
    if (last == L'で' && (prev == L'ん' || (prev == L'い' && s.size() >= 3 && IsK(s[s.size() - 3]) && s.size() <= 5) || ew(L"ないで"))) {
        if (!(ClassOfEnd(s.substr(0, s.size() - 1)))) { c.kind = Chunk::PRED; return c; }
    }
    static constexpr std::wstring_view kPred[] = {L"たら", L"だら", L"れば", L"けば", L"せば", L"てば", L"めば", L"べば", L"えば", L"げば", L"ねば", L"ければ",
        L"ので", L"のに", L"けど", L"けれど", L"けれども", L"ですが", L"ますが", L"ませんが", L"たが", L"だが", L"るが", L"ないが", L"しいが", L"ながら", L"たり",
        L"だり", L"たし", L"るし", L"いし", L"だし", L"ても", L"んでも", L"たから", L"るから", L"いから", L"だから", L"ですから", L"ますから", L"てから", L"んでから",
        L"ように", L"ために", L"うちに", L"とき", L"ときに", L"ときは", L"時に", L"時は", L"ため", L"まま", L"たあと", L"た後", L"た後に", L"た後で", L"前に", L"てて",
        L"るまで", L"くまで", L"すまで", L"つまで", L"むまで", L"うまで", L"ぶまで", L"ないまで", L"るまでに", L"くまでに", L"すまでに", L"るより", L"たより", L"るほど", L"るまでは",
        L"ないと", L"ると", L"うと", L"くと", L"すと", L"つと", L"むと", L"ぶと", L"たと", L"だと", L"てと", L"いと", L"よと", L"かと", L"なら", L"ねと"};
    for (auto k : kPred) {
        if (!ew(k)) continue;
        if ((k == L"前に" || k == L"時に" || k == L"時は") && !(s.size() > k.size() && IsH(s[s.size() - k.size() - 1]))) continue; // (二時間前に, 三時に)
        if (k == L"なら" && s.size() > 2 && IsNounCh(s[s.size() - 3])) continue;
        if (k == L"くまで" && s.size() > 3 && std::wstring_view(L"遅近遠早").find(s[s.size() - 4]) != std::wstring_view::npos) continue;
        if ((k == L"いと" || k == L"いし" || k == L"たが") && s.size() <= k.size()) continue;
        if ((k == L"のに" || k == L"ので") && (ew(L"ものに") || ew(L"もので"))) continue; // (新しい|ものに)
        if (s == L"わたし" || s == L"ふたり" || s == L"ぼくと") continue;
        c.kind = Chunk::PRED;
        return c;
    }
    // particles
    static constexpr std::wstring_view kPart[] = {L"までには", L"までに", L"までは", L"だけは", L"だけを", L"だけが", L"だけで", L"だけに", L"には", L"では", L"へは", L"とは",
        L"からは", L"にも", L"でも", L"へも", L"とも", L"から", L"まで", L"なら", L"しか", L"だけ", L"より", L"って", L"とか", L"など", L"を", L"が", L"は", L"も", L"に",
        L"へ", L"で", L"と", L"や", L"の"};
    for (auto p : kPart) {
        if (!ew(p) || s.size() == p.size()) continue;
        c.noun = before + s.substr(0, s.size() - p.size());
        c.part = std::wstring(p);
        c.kind = p == L"の" ? Chunk::GEN : Chunk::ARG;
        return c;
    }
    if (IsNounCh(last)) { c.kind = Chunk::BARE; c.noun = before + s; return c; }
    if (std::wstring_view(L"るただいなうくぐすつぬぶむ").find(last) != std::wstring_view::npos) { c.kind = Chunk::ATTR; c.noun = before + s; return c; }
    c.kind = Chunk::OTHER;
    c.noun = before + s;
    return c;
}

inline bool OnlyParticle(const std::wstring& s) {
    for (auto p : {L"までには", L"までに", L"までは", L"だけは", L"だけを", L"だけが", L"だけで", L"だけに", L"には", L"では", L"へは", L"とは", L"からは", L"にも", L"でも", L"から",
                   L"まで", L"なら", L"しか", L"だけ", L"を", L"が", L"は", L"も", L"に", L"へ", L"で", L"と", L"の"})
        if (s == p) return true;
    return false;
}

// The clauses before the verb as chunks, nearest last. A clause is cut after a particle that is followed by a noun
// character, and after a 、.
inline std::vector<Chunk> MakeChunks(const std::vector<std::wstring>& left) {
    std::vector<Chunk> v;
    for (const std::wstring& c : left) {
        size_t a = 0;
        for (size_t k = 1; k <= c.size(); ++k) {
            const bool end = k == c.size();
            const bool cut = !end && (c[k - 1] == L'、' || c[k - 1] == L'。' ||
                                      (IsNounCh(c[k]) && std::wstring_view(L"をがはもにでとへてやば").find(c[k - 1]) != std::wstring_view::npos && k - a >= 2) ||
                                      (IsNounCh(c[k]) && c[k - 1] == L'の' && k - a >= 2));
            if (!end && !cut) continue;
            // (the noun keeps what the clause has before it after the last 、: 女の子を, 時計の針が)
            std::wstring before;
            if (a > 0 && c[a - 1] == L'の') {
                size_t b = c.rfind(L'、', a);
                before = c.substr(b == std::wstring::npos ? 0 : b + 1, a - (b == std::wstring::npos ? 0 : b + 1));
            }
            Chunk ch = MakeChunk(c.substr(a, k - a), before);
            if (ch.s.empty()) { // a 、 of its own
                if (!v.empty()) v.back().comma = v.back().comma || ch.comma;
                a = k;
                continue;
            }
            // 苦しくなった|ら, 来た|から: the end of the clause before stands alone
            if (!v.empty() && !v.back().comma && (v.back().kind == Chunk::ATTR || v.back().kind == Chunk::PRED)) {
                bool tail = false;
                for (auto x : {L"ら", L"り", L"ば", L"ので", L"のに", L"けど", L"けれど", L"から", L"し", L"と", L"なら", L"ながら", L"ても", L"でも", L"たら", L"だら"}) if (ch.s == x) tail = true;
                if (tail) {
                    Chunk m = MakeChunk(v.back().s + ch.s, std::wstring());
                    if (m.kind == Chunk::PRED) {
                        m.comma = ch.comma;
                        v.back() = std::move(m);
                        a = k;
                        continue;
                    }
                }
            }
            // 来客|が, 五時|までには: the particle is a clause of its own
            if (!v.empty() && !v.back().comma && (v.back().kind == Chunk::BARE || v.back().kind == Chunk::QTY || (v.back().kind == Chunk::GEN && ch.s != L"の")) && OnlyParticle(ch.s)) {
                Chunk& p = v.back();
                if (p.kind == Chunk::GEN) p.noun = p.s;
                p.part = ch.s;
                p.s += ch.s;
                p.comma = ch.comma;
                p.kind = ch.s == L"の" ? Chunk::GEN : Chunk::ARG;
                a = k;
                continue;
            }
            // 人物|関係図を, 二|対|一で: the first half of a compound noun is no argument
            if (!v.empty() && v.back().kind == Chunk::BARE && !v.back().comma && (ch.kind == Chunk::ARG || ch.kind == Chunk::GEN || ch.kind == Chunk::BARE) &&
                !ch.noun.empty() && IsNounCh(ch.noun[0]) && IsNounCh(v.back().noun.back()) && !(ClassOfEnd(v.back().noun) & T) &&
                (v.back().noun.size() >= 2 || IsNumCh(v.back().noun[0]) || IsNumCh(ch.noun[0]))) {
                const std::wstring whole = v.back().s + ch.s;
                ch.noun = v.back().noun + ch.noun;
                if (IsCounterText(whole)) { ch.kind = Chunk::QTY; ch.noun = ch.s = whole; ch.part.clear(); }
                v.pop_back();
            }
            if (!v.empty() && v.back().kind == Chunk::ATTR && ch.kind == Chunk::ARG && (ch.noun == L"もの" || ch.noun == L"物" || ch.noun == L"ところ" || ch.noun == L"やつ"))
                ch.noun = v.back().s + ch.noun;
            if (!v.empty() && v.back().kind == Chunk::BARE && !v.back().comma && (ch.kind == Chunk::ARG || ch.kind == Chunk::GEN) &&
                StartsAny(ch.noun, {L"さん", L"さま", L"ちゃん", L"くん", L"たち", L"様", L"君", L"屋"})) {
                ch.noun = v.back().noun + ch.noun;
                v.pop_back();
            }
            v.push_back(std::move(ch));
            a = k;
        }
    }
    return v;
}

struct Input1210 {
    const std::wstring& reading;            // the clause's reading
    const std::wstring& t;                  // its #1 text
    const std::vector<std::wstring>& left;  // the clauses before it (text)
    const std::vector<std::wstring>& right; // the clauses after it (text)
    int bits;
};

// Where a verb may begin inside a clause: at its start, after a particle, a noun, 一つ, 少し or the く of an adjective (not
// inside a compound verb, 話し|かける).
inline bool Boundary(const std::wstring& r, const std::wstring& t, size_t i, size_t j) {
    if (i == 0 || j == 0) return i == 0 && j == 0;
    const wchar_t c = t[j - 1];
    if (IsH(c)) return c == r[i - 1] && (std::wstring_view(L"をにがはでともへやのらて").find(c) != std::wstring_view::npos ||
                                         (j >= 2 && ((c == L'つ' && IsNumCh(t[j - 2])) || (c == L'し' && t[j - 2] == L'少') || (c == L'く' && AdjKu(t.substr(0, j))))));
    return IsNounCh(c) && i >= 2;
}

// The clause ends with the verb read `kana` + ... from reading position i on, spelled `sp` for the first `len` kana.
// `comp` (optional): the first half of a compound verb counts too (撮り|直して: 撮 + one okurigana + a Kanji); it receives
// the text position after that okurigana (0 = not a compound).
inline bool SpelledAt(const std::wstring& r, const std::wstring& t, size_t i, std::wstring_view sp, size_t len, size_t& jOut, size_t* comp = nullptr) {
    if (comp) *comp = 0;
    if (i + len > r.size()) return false;
    const size_t n = sp.size() + (r.size() - i - len);
    if (n <= t.size()) {
        const size_t j = t.size() - n;
        if (t.compare(j, sp.size(), sp.data(), sp.size()) == 0 && t.compare(j + sp.size(), std::wstring::npos, r, i + len, std::wstring::npos) == 0 &&
            Boundary(r, t, i, j)) { jOut = j; return true; }
    }
    if (!comp || sp.empty() || !IsK(sp[0]) || i + len + 1 >= r.size() || !IsH(t.back())) return false;
    for (size_t j = 0; j + sp.size() + 1 < t.size(); ++j) {
        if (t.compare(j, sp.size(), sp.data(), sp.size()) != 0 || t[j + sp.size()] != r[i + len] || !IsK(t[j + sp.size() + 1])) continue;
        if (!((i == 0 && j == 0) || (i > 0 && j > 0 && IsH(t[j - 1]) && Boundary(r, t, i, j)))) continue;
        jOut = j;
        *comp = j + sp.size() + 1;
        return true;
    }
    return false;
}

inline bool AttrForm(std::wstring_view rv) { // the verb form can stand before a noun
    return !rv.empty() && std::wstring_view(L"るただいくうすつぐぶむぬ").find(rv.back()) != std::wstring_view::npos;
}

struct Decider {
    const Input1210& in;
    const std::wstring& r;
    const std::wstring& t;
    std::wstring L_, R_;      // the text before / after the clause
    mutable std::vector<Chunk> base; // the chunks of the clauses before (made when a rule first asks for them)
    mutable bool chunked = false;
    std::wstring* out;
    const wchar_t* why = nullptr;

    explicit Decider(const Input1210& i, std::wstring* o) : in(i), r(i.reading), t(i.t), out(o) {
        for (const auto& c : i.left) L_ += c;
        for (const auto& c : i.right) R_ += c;
    }
    std::vector<Chunk> ChunksTo(size_t j) const {
        if (!chunked) { base = MakeChunks(in.left); chunked = true; }
        std::vector<Chunk> v = base;
        if (j > 0) { for (Chunk& c : MakeChunks({ t.substr(0, j) })) v.push_back(std::move(c)); }
        return v;
    }
    // Respell the verb at (i, j): `sp` for its first `len` kana. compText / compRead: the end of the first half of a
    // compound verb in the text / the reading (0 = the verb runs to the end of the clause).
    size_t compText = 0, compRead = 0;
    bool Set(size_t j, std::wstring_view sp, size_t i, size_t len, const wchar_t* w) {
        std::wstring o = t.substr(0, j);
        o += sp;
        if (compText) {
            if (compRead > i + len) o += r.substr(i + len, compRead - i - len);
            o += t.substr(compText);
        } else o += r.substr(i + len);
        if (o == t) return false;
        *out = o;
        why = w;
        return true;
    }

    // A verb in Kana starts here: the clause's start, or after a noun and its particle (絵に|かく, not とに|かく).
    bool KanaStart(size_t j) const {
        if (j == 0 || t[j - 1] == L'を') return true;
        // 細|かくない, 暖|かくなる, 柔ら|かく: the end of an adjective
        if (j < t.size() && t[j] == L'か' && (std::wstring_view(L"細暖温").find(t[j - 1]) != std::wstring_view::npos || (t[j - 1] == L'ら' && j >= 2 && IsK(t[j - 2])))) return false;
        for (size_t k = 0; k < j; ++k) if (IsNounCh(t[k])) return true;
        return false;
    }

    // The kana the next clause starts with (直した -> なおした): a verb may be cut in two clauses (とれ|たら, はり|直した).
    std::wstring Next() const {
        if (R_.empty()) return std::wstring();
        static constexpr std::pair<wchar_t, std::wstring_view> kRead[] = {{L'直', L"なお"}, {L'過', L"す"}, {L'始', L"はじ"}, {L'続', L"つづ"}, {L'終', L"おわ"}, {L'忘', L"わす"}, {L'切', L"き"}};
        for (const auto& p : kRead) if (R_[0] == p.first) return std::wstring(p.second) + R_.substr(1);
        size_t e = 0;
        while (e < R_.size() && IsH(R_[e])) ++e;
        return R_.substr(0, e);
    }

    // (1) the groups
    bool RunGroups() {
        const std::wstring next = Next();
        for (const Group& g : ParsedGroups()) {
            if (!(in.bits & g.d->bit)) continue;
            const std::wstring_view stem(g.d->stem);
            for (size_t i = 0; i + stem.size() <= r.size(); ++i) {
                if (r.compare(i, stem.size(), stem.data(), stem.size()) != 0) continue;
                const std::wstring_view rest = std::wstring_view(r).substr(i + stem.size());
                if (rest.empty() && (g.d->klass != L'i' || next.compare(0, 2, L"すぎ") != 0)) continue;
                std::wstring whole(rest); // (what follows the stem, over the clause's end if the verb is cut there)
                if (g.d->klass && !CollocationTable::ConjOk(g.d->klass, rest, stem.size())) {
                    // (only a stem that cannot end a clause itself: at most one kana after the shared part)
                    whole += next;
                    if (next.size() < 2 || rest.size() > 1 || !CollocationTable::ConjOk(g.d->klass, whole, stem.size())) continue;
                }
                if (!g.forms.empty()) {
                    bool ok = false;
                    for (const auto& f : g.forms) if (rest.substr(0, f.size()) == f) { ok = true; break; }
                    if (!ok) continue;
                }
                size_t j = 0;
                int cur = -1;
                bool found = false, kana = false;
                compText = compRead = 0;
                for (size_t s = 0; s < g.w.size() && !found; ++s)
                    if (g.d->s[s].len > 0 && SpelledAt(r, t, i, g.d->s[s].w, (size_t)g.d->s[s].len, j, &compText)) {
                        cur = (int)s;
                        found = true;
                        if (compText) compRead = i + (size_t)g.d->s[s].len + 1;
                    }
                for (size_t x = 0; x < g.extra.size() && !found; ++x)
                    if (SpelledAt(r, t, i, g.extra[x].first, (size_t)g.extra[x].second, j)) found = true;
                if (!found && SpelledAt(r, t, i, std::wstring_view(r).substr(i, 1), 1, j) && KanaStart(j)) {
                    // (written in Kana)
                    for (size_t s = 0; s < g.w.size(); ++s) if (g.d->s[s].len == 0) { cur = (int)s; found = true; }
                    if (!found && (g.d->flags & 1)) found = true;
                    kana = true;
                }
                if (!found) continue;
                if (g.d->flags & 2) {
                    const std::wstring LT = L_ + t.substr(0, j);
                    if (!LT.empty() && (LT.back() == L'て' || (LT.back() == L'で' && LT.size() >= 2 && (LT[LT.size() - 2] == L'ん' || LT[LT.size() - 2] == L'い')))) continue;
                }
                if (Score(g, i, j, cur, kana, whole)) return true;
                compText = compRead = 0;
                break;
            }
        }
        return false;
    }

    bool Score(const Group& g, size_t i, size_t j, int cur, bool kana, std::wstring_view rest) {
        const std::vector<Chunk> cs = ChunksTo(j);
        const size_t n = g.w.size();
        std::vector<int> sc(n, 0);
        const std::wstring_view rv = std::wstring_view(r).substr(i);
        const wchar_t kl = g.d->klass;
        const bool potential = kl && kl != L'1' && CollocationTable::IsGodanPotential(kl, rest);
        const bool tai = rest.size() >= 2 && (rest.substr(0, 2) == L"たい" || (rest.size() >= 3 && rest.substr(1, 2) == L"たい"));
        const bool howto = rv.find(L"かた") != std::wstring_view::npos;
        if (potential && (g.d->flags & 4)) return false;
        bool first = true, crossed = false, rel = false, unknownObj = false, objSeen = false, manner = false, mannerObj = false;
        int preds = 0;
        std::vector<int> direct(n, 0), own(n, 0);
        bool owned = false;
        for (size_t k = cs.size(); k-- > 0;) {
            const Chunk& c = cs[k];
            if (c.kind == Chunk::PRED) {
                ++preds;
                manner = preds == 1 && (EndsWith(c.s, L"て") || EndsWith(c.s, L"で") || EndsWith(c.s, L"ながら") || EndsWith(c.s, L"ずに"));
                crossed = true;
                continue;
            }
            if (c.kind == Chunk::ATTR) {
                const bool adj = c.s.size() >= 2 && ((c.s.back() == L'い' && !EndsWith(c.s, L"ない") && !EndsWith(c.s, L"たい")) || c.s.back() == L'な');
                if (first) crossed = true;
                else if (!adj) rel = true;
                continue;
            }
            if (c.kind == Chunk::OTHER) continue;
            if (c.kind == Chunk::ADVB) {
                if (!crossed && !rel)
                    for (size_t s = 0; s < n; ++s) for (const auto& a : g.w[s].adv) if (EndsWith(c.s, a)) { sc[s] += 2; break; }
                continue;
            }
            uint16_t roles = 0;
            bool topic = false;
            const std::wstring& p = c.part;
            if (c.kind == Chunk::QTY) {
                bool hit = false;
                for (size_t s = 0; s < n; ++s) if (NounMatch(g.w[s], c.noun, WO | GA)) { if (!crossed && !rel) { sc[s] += 3; hit = true; } }
                for (size_t s = 0; s < n && !hit; ++s) for (const auto& a : g.w[s].adv) if (EndsWith(c.s, a)) { sc[s] += 2; break; }
                continue;
            }
            if (c.kind == Chunk::BARE) { roles = WO | GA; topic = c.comma; }
            else if (c.kind == Chunk::GEN) {
                if (first && !crossed && (howto || AttrForm(rv))) roles = howto ? (WO | GA) : GA | (potential ? WO : 0);
                else continue;
            }
            else if (p == L"を" || p == L"だけを") roles = potential && (g.d->flags & 8) ? 0 : (uint16_t)(WO | WOS);
            else if (p == L"が" || p == L"だけが") roles = (uint16_t)(GA | (potential || tai ? WO : 0));
            else if (p == L"は" || p == L"も" || p == L"って" || p == L"なら" || p == L"しか" || p == L"だけ" || p == L"とか" || p == L"など" || p == L"だけは") { // (や joins two nouns: 時間や|泊まる場所)
                roles = WO | GA;
                topic = p == L"は" || p == L"も" || p == L"なら";
            }
            else if (p == L"に" || p == L"には" || p == L"にも" || p == L"へ" || p == L"へは" || p == L"へも" || p == L"まで" || p == L"までに" || p == L"までには" || p == L"までは" || p == L"だけに") roles = NI;
            else if (p == L"で" || p == L"では" || p == L"だけで") roles = DE;
            else if (p == L"でも") roles = DE | WO | GA;
            else if (p == L"と" || p == L"とは" || p == L"とも") roles = TO;
            else if (p == L"から" || p == L"からは") roles = KARA;
            else continue;
            // one object per verb: 娘は毎晩これを|読んで (the topic is not what is read), 〜ことを、心配を|かけて
            if (objSeen) roles &= (uint16_t)~(p == L"を" || p == L"だけを" ? (WO | WOS) : WO);
            if (!crossed && !rel && (p == L"を" || p == L"だけを")) objSeen = true;
            int w = (crossed || rel) ? (topic ? 2 : 1) : (first ? 4 : 3);
            if (crossed && !rel && manner && preds == 1) {
                if (mannerObj && !objSeen && (p == L"を" || topic)) { w = 3; if (p == L"を") objSeen = true; }
                else if (p == L"を") mannerObj = true;
            }
            bool hit = false;
            for (size_t s = 0; s < n; ++s) if (NounMatch(g.w[s], c.noun, roles)) {
                sc[s] += w;
                hit = true;
                if (w >= 3) ++direct[s];
                if (w >= 3 && (p == L"を" || (p == L"が" && !objSeen && kl != L'i'))) { own[s] = 1; owned = true; }
            }
            if (!hit && !crossed && !rel && (p == L"を" || (p == L"が" && (potential || kl == L'1' || g.d->klass == 0)))) unknownObj = true;
            first = false;
        }
        // the noun the verb modifies (撮った|写真, 泊まる|宿)
        for (size_t s = 0; s < n; ++s) {
            bool hit = false;
            for (const auto& x : g.w[s].next) if (R_.compare(0, x.size(), x) == 0 && !(R_.size() > x.size() && IsK(x.back()) && IsK(R_[x.size()]))) { hit = true; break; }
            if (!hit && !objSeen && AttrForm(rv)) {
                size_t e = 0;
                while (e < R_.size() && e < 8 && IsNounCh(R_[e])) ++e;
                if (e > 0 && NounMatch(g.w[s], R_.substr(0, e), WO | GA) &&
                    (g.w[s].m.count(R_.substr(0, e)) || (ClassOfEnd(R_.substr(0, e)) & g.w[s].clsWo & (C | M)))) hit = true;
            }
            if (hit) sc[s] += 3;
            const std::wstring LT = L_ + t.substr(0, j);
            int st = 0;
            for (const auto& x : g.w[s].strong) if (HasWord(LT, x) || HasWord(R_, x)) { if (++st >= 2) break; }
            if (st) sc[s] += unknownObj || (owned && !own[s]) ? 1 : (st >= 2 ? 4 : 3);
            int cu = 0;
            for (const auto& x : g.w[s].cue) if (HasWord(LT, x) || HasWord(R_, x)) { if (++cu >= 2) break; }
            sc[s] += cu;
        }
        int best = -1;
        for (size_t s = 0; s < n; ++s) if (best < 0 || sc[s] > sc[(size_t)best]) best = (int)s;
        for (size_t s = 0; s < n; ++s) if ((int)s != best && sc[s] == sc[(size_t)best]) return false;
        if (best < 0 || best == cur) return false;
        const int bv = sc[(size_t)best], cv = cur >= 0 ? sc[(size_t)cur] : 0;
        if (bv < (kana && cur < 0 ? 4 : 3) || bv - cv < 2) return false;
        if (cur < 0 && !kana && !direct[(size_t)best]) return false; // (a noun of the same reading, 服: only with the verb's argument)
        const SenseDef& d = g.d->s[best];
        return Set(j, d.len ? std::wstring_view(d.w) : std::wstring_view(r).substr(i, 1), i, d.len ? (size_t)d.len : 1, L"group");
    }

    bool RunPatterns();
};

} // namespace v1210
} // namespace vsense

// ---- (2) sentence patterns ----
namespace vsense {
namespace v1210 {

// A person who is told something (先生に言う); not a shop or a clinic named by its keeper (歯医者に行く, 花屋さんに行く).
inline bool Told(const std::wstring& noun) {
    static const Words w = ParseEvidence(
        L"に:先生 母 父 妻 夫 兄 姉 弟 妹 息子 娘 子供 子ども 家族 皆 みんな 皆さん お客様 お客さん 客 店員 上司 部長 課長 社長 店長 先輩 後輩 同僚 友達 友だち 友人 "
        L"スタッフ 相手 本人 主人 祖父 祖母 孫 両親 親 社員 新人 監督 コーチ 旦那 奥さん 嫁 彼氏 彼女 彼 仲間 生徒 学生 患者 看護師 担当者 係員 係の人 大家 管理人 "
        L"管理会社 駅員 警官 警察官 隣人 近所の人 隣の人 ママ パパ お母さん お父さん おばあちゃん おじいちゃん 母親 父親 義母 義父 部下 親戚 店主 運転手 誰 誰か 誰に "
        L"他人 たち 業者 メーカー 事務局 学校側 店側 会社側 先方 弁護士 税理士 美容師 医師 秘書 役員 部員 選手 幹事 さん ちゃん くん 君 様 自分 私 僕 俺 あなた "
        L"担任 上の人 周り 周りの人 人 主任 係長 専務 常務 会長 理事長 オーナー マスター 女将 大将 上司 マネージャー リーダー キャプテン 部活の先輩");
    if (!NounMatch(w, noun, NI)) return false;
    for (auto x : {L"医者さん", L"歯医者", L"医者", L"屋さん", L"獣医", L"床屋", L"家"}) if (EndsWith(noun, x)) return false;
    return true;
}

inline bool PlaceNoun(const std::wstring& noun) {
    if (Told(noun)) return false;
    return (ClassOfEnd(noun) & (L | F)) != 0 || EndsWith(noun, L"方") || EndsWith(noun, L"ほう") || EndsWith(noun, L"ところ") || EndsWith(noun, L"所") ||
           EndsWith(noun, L"どこ") || EndsWith(noun, L"どこか") || EndsWith(noun, L"そこ") || EndsWith(noun, L"ここ") || EndsWith(noun, L"こっち") ||
           EndsWith(noun, L"そっち") || EndsWith(noun, L"あっち") || EndsWith(noun, L"上") || EndsWith(noun, L"外") || EndsWith(noun, L"山") || EndsWith(noun, L"海") ||
           EndsWith(noun, L"川") || EndsWith(noun, L"県") || EndsWith(noun, L"市") || EndsWith(noun, L"町") || EndsWith(noun, L"村") || EndsWith(noun, L"国");
}

// 見に / 買いに / 会いに ...: what one comes or goes for (not お祭りに, 代わりに).
inline bool Purpose(const std::wstring& LT) {
    for (auto x : {L"見に", L"買いに", L"売りに", L"取りに", L"会いに", L"食べに", L"飲みに", L"遊びに", L"迎えに", L"借りに", L"返しに", L"習いに", L"聞きに", L"渡しに", L"届けに", L"直しに", L"探しに",
                   L"泊まりに", L"泳ぎに", L"撮りに", L"言いに", L"謝りに", L"手伝いに", L"受け取りに", L"引き取りに", L"選びに", L"調べに", L"相談しに", L"頼みに", L"助けに", L"呼びに", L"払いに"})
        if (EndsWith(LT, x)) return !EndsWith(LT, L"花見に") && !EndsWith(LT, L"月見に");
    return false;
}

inline bool Decider::RunPatterns() {
    const int bits = in.bits;
    auto has = [&](std::initializer_list<const wchar_t*> l) { return HasAnyWord(L_, l) || HasAnyWord(R_, l) || HasAnyWord(t, l); };
    const std::wstring_view RV(R_);
    const std::wstring_view RC = !RV.empty() && RV[0] == L'、' ? RV.substr(1) : RV;

    // (spellings no word has, whatever stands around)
    if (bits & 2) {
        auto swap = [&](std::wstring_view a, std::wstring_view b2) {
            const size_t p = t.find(a);
            if (p == std::wstring::npos) return false;
            *out = t.substr(0, p) + std::wstring(b2) + t.substr(p + a.size());
            why = L"form";
            return true;
        };
        if (r.find(L"かいだ") != std::wstring::npos && swap(L"書いだ", L"嗅いだ")) return true;
        if (r.find(L"かいで") != std::wstring::npos && swap(L"書いで", L"嗅いで")) return true;
        if (r.find(L"あい") != std::wstring::npos) {
            for (auto x : {L"空い", L"開い"}) for (auto y : {L"ます", L"まし", L"ませ", L"たい", L"たく", L"たか"}) {
                const std::wstring a = std::wstring(x) + y;
                const size_t p = t.find(a);
                if (p == std::wstring::npos) continue;
                const std::vector<Chunk> cs = ChunksTo(p);
                bool fits = false;
                for (size_t k = cs.size(); k-- > 0 && !fits;) {
                    if (cs[k].kind == Chunk::PRED) break;
                    if (cs[k].kind == Chunk::ARG && (cs[k].part == L"が" || cs[k].part == L"は" || cs[k].part == L"に") && (ClassOfEnd(cs[k].noun) & (G | Y)) &&
                        !(ClassOfEnd(cs[k].noun) & P)) fits = true;
                }
                return swap(a, std::wstring(fits ? L"合い" : L"会い") + y);
            }
        }
        if (r.find(L"かかされ") != std::wstring::npos && swap(L"欠かされ", L"書かされ")) return true;
        if (r.find(L"うちわすれ") != std::wstring::npos && swap(L"うち忘れ", L"打ち忘れ")) return true;
        if (r.find(L"とりす") != std::wstring::npos && (swap(L"鳥すぎ", L"取りすぎ") || swap(L"鳥過ぎ", L"取り過ぎ"))) return true;
        if (r.find(L"なきす") != std::wstring::npos && (swap(L"無きすぎ", L"泣きすぎ") || swap(L"無き過ぎ", L"泣き過ぎ"))) return true;
        if (r.find(L"さしひ") != std::wstring::npos && swap(L"指し引", L"差し引")) return true;
        if (r.find(L"あかな") != std::wstring::npos)
            for (auto x : {L"い", L"か", L"く"}) if (swap(std::wstring(L"赤な") + x, std::wstring(EndsWith(L_, L"席が") || EndsWith(L_, L"手が") || EndsWith(L_, L"時間が") || EndsWith(L_, L"予定が") || EndsWith(L_, L"部屋が") || EndsWith(L_, L"枠が") ? L"空かな" : L"開かな") + x)) return true;
        // 昼から|降り出した
        if (r.find(L"ふりだ") != std::wstring::npos && !HasAny(L_ + t, {L"を", L"話", L"手", L"首", L"腰", L"尻尾", L"小切手", L"サイコロ", L"賽"}))
            for (auto x : {L"した", L"して", L"し、", L"しそ", L"す"}) if (swap(std::wstring(L"振り出") + x, std::wstring(L"降り出") + x)) return true;
        if (r.find(L"うらうつり") != std::wstring::npos && swap(L"裏移り", L"裏写り")) return true;
        if (r.find(L"ほしいもの") != std::wstring::npos) {
            const size_t p = t.find(L"干し芋の");
            if (p != std::wstring::npos) {
                const std::wstring af = t.substr(p + 4) + R_;
                if (StartsAny(af, {L"リスト", L"ある", L"あっ", L"あれ", L"が", L"は", L"を", L"も", L"なに", L"何", L"ない", L"なか", L"だ", L"です"}) && swap(L"干し芋の", L"欲しいもの")) return true;
            }
        }
        // 五分ほど|煮込む
        if (r.compare(0, 2, L"にこ") == 0 && t.size() > 2 && t.compare(0, 2, L"に混") == 0) {
            for (auto x : {L"ほど", L"分", L"時間", L"火で", L"よく", L"じっくり", L"くらい", L"ぐらい", L"コトコト"})
                if (EndsWith(L_, x) && ((x[0] != L'分' && x[0] != L'時') || (L_.size() > std::wstring_view(x).size() && IsNumCh(L_[L_.size() - std::wstring_view(x).size() - 1])))) { *out = L"煮込" + t.substr(2); why = L"nikomu"; return true; }
        }
        // (cut in two clauses: レジ|じめが, タイムカードの|うち|わすれ)
        if (r.compare(0, 2, L"じめ") == 0 && t.compare(0, 2, L"じめ") == 0)
            for (auto x : {L"レジ", L"一本", L"三本", L"月末"}) if (EndsWith(L_, x)) { *out = L"締め" + t.substr(2); why = L"jime"; return true; }
        if (r == L"うち" && (t == L"うち" || t == L"内" || t == L"家") && (EndsWith(L_, L"を") || EndsWith(L_, L"の")) && StartsAny(RV, {L"忘れ", L"わすれ"}) &&
            !StartsAny(RV, {L"忘れ物", L"忘れもの", L"わすれもの"})) { *out = L"打ち"; why = L"uchi-wasure"; return true; }
        if (r.find(L"じめ") != std::wstring::npos)
            for (auto x : {L"レジ", L"一本", L"三本", L"月末"}) if (swap(std::wstring(x) + L"じめ", std::wstring(x) + L"締め")) return true;
        if (r.find(L"つれられ") != std::wstring::npos && swap(L"釣れられ", L"連れられ")) return true;
        if (r.find(L"いれ") != std::wstring::npos && r.find(L"いれば") == std::wstring::npos) {
            const size_t p = t.find(L"要れ");
            if (p != std::wstring::npos && (p == 0 || !IsK(t[p - 1])) && swap(L"要れ", L"入れ")) return true;
        }
    }
    // (a compound verb split at its first half: 差し直す, 〜り替える)
    if ((bits & 256) && t.find(L"指し直") != std::wstring::npos && !has({L"将棋", L"囲碁", L"一手", L"対局"})) {
        const size_t p = t.find(L"指し直");
        *out = t.substr(0, p) + L"差" + t.substr(p + 1);
        why = L"sashinaosu";
        return true;
    }
    {
        auto tailIs = [&](std::wstring_view x) { return EndsWith(t, x) && (t.size() == x.size() || IsH(t[t.size() - x.size() - 1])); };
        auto tailTo = [&](size_t n, std::wstring_view x) { *out = t.substr(0, t.size() - n) + std::wstring(x); why = L"split"; return true; };
        if ((bits & 256) && EndsWith(r, L"さし") && tailIs(L"指し") && StartsAny(RV, {L"直", L"なお"}) && !has({L"将棋", L"囲碁", L"一手", L"対局"})) return tailTo(2, L"差し");
        if ((bits & 2) && r == L"たけ" && t == L"長け" && !EndsWith(L_, L"に") && !EndsWith(L_, L"も") && StartsAny(RV, {L"た", L"て", L"る", L"な", L"ま", L"そ"})) return tailTo(2, L"炊け");
        if ((bits & 2) && EndsWith(r, L"つれ") && tailIs(L"釣れ") && StartsAny(RV, {L"られ"})) return tailTo(2, L"連れ");
    }
    // money advanced, not a house rebuilt; 発送をもって代えさせて
    if (bits & 16384) {
        const size_t p = t.find(L"建て替え");
        if (p != std::wstring::npos && !HasAny(L_ + R_ + t, {L"家", L"ビル", L"マンション", L"アパート", L"校舎", L"庁舎", L"建物", L"住宅", L"老朽", L"耐震", L"工事", L"社屋", L"ホテル", L"駅", L"館", L"棟"}) &&
            HasAny(t.substr(p + 4) + R_ + L_, {L"くれ", L"もら", L"おい", L"おく", L"おき", L"お金", L"代", L"円", L"ありがと", L"払", L"精算"})) {
            *out = t;
            (*out)[p] = L'立';
            why = L"tatekae";
            return true;
        }
    }
    if (bits & 4) {
        if (EndsWith(L_, L"もって"))
            for (auto x : {L"変えさせて", L"替えさせて", L"換えさせて"}) if (t.compare(0, 5, x) == 0) { *out = t; (*out)[0] = L'代'; why = L"motte-kae"; return true; }
        static constexpr std::wstring_view kKae[] = {L"作り変え", L"入れ変え", L"取り変え", L"貼り変え", L"張り変え", L"差し変え", L"植え変え", L"塗り変え", L"建て変え",
                                                      L"切り変え", L"組み変え", L"並べ変え", L"着変え", L"衣変え"};
        static constexpr std::wstring_view kKan[] = {L"言い変え", L"書き変え", L"置き変え", L"乗り変え", L"引き変え"};
        for (auto x : kKae) { const size_t p = t.find(x); if (p != std::wstring::npos) { *out = t; (*out)[p + x.size() - 2] = L'替'; why = L"kae"; return true; } }
        for (auto x : kKan) { const size_t p = t.find(x); if (p != std::wstring::npos) { *out = t; (*out)[p + x.size() - 2] = L'換'; why = L"kae"; return true; } }
    }

    for (size_t i = 0; i + 1 < r.size(); ++i) {
        const std::wstring_view rv = std::wstring_view(r).substr(i);
        if (std::wstring_view(L"いみきかつなおむたとさはしすのあうよまふに").find(rv[0]) == std::wstring_view::npos) continue;
        size_t j = 0;
        auto at = [&](std::wstring_view sp, size_t len) { return SpelledAt(r, t, i, sp, len, j); }; // (j only on success)
        auto kana = [&]() { size_t q = 0; return SpelledAt(r, t, i, rv.substr(0, 1), 1, q) && KanaStart(q) && at(rv.substr(0, 1), 1); };
        std::wstring LT;
        std::vector<Chunk> cs;
        const Chunk* a1 = nullptr;      // the nearest argument in the verb's own clause
        std::vector<const Chunk*> args; // all of them, nearest first
        std::vector<const Chunk*> advs;
        bool te = false;                // a te-form right before
        const Chunk* pred = nullptr;    // the clause end the arguments stop at
        auto view = [&]() {
            a1 = pred = nullptr;
            args.clear();
            advs.clear();
            te = false;
            LT = L_ + t.substr(0, j);
            cs = ChunksTo(j);
            bool wo = false;
            for (size_t k = cs.size(); k-- > 0;) {
                const Chunk& c = cs[k];
                if (c.kind == Chunk::ARG && c.part == L"を") { if (wo) continue; wo = true; } // (the second one belongs to a relative clause)
                if (c.kind == Chunk::PRED) { pred = &c; if (args.empty() && advs.empty()) te = !c.s.empty() && (c.s.back() == L'て' || c.s.back() == L'で'); break; }
                if (c.kind == Chunk::ADVB || c.kind == Chunk::QTY) { if (args.empty()) advs.push_back(&c); if (c.kind == Chunk::QTY) args.push_back(&c); continue; }
                if (c.kind == Chunk::ARG || c.kind == Chunk::BARE || c.kind == Chunk::GEN) { args.push_back(&c); continue; }
                if (c.kind == Chunk::ATTR && args.empty()) { pred = &c; break; }
            }
            // (a time without a particle is no argument: 母が|昔|言っていた)
            for (const Chunk* c : args) if (c->kind != Chunk::QTY && !(c->kind == Chunk::BARE && !c->comma && (ClassOfEnd(c->noun) & T))) { a1 = c; break; }
        };
        auto adv = [&](std::initializer_list<const wchar_t*> l) {
            for (const Chunk* c : advs) for (auto x : l) if (EndsWith(c->s, x)) return true;
            return false;
        };
        auto part = [&](const Chunk* c, std::initializer_list<const wchar_t*> l) {
            if (!c) return false;
            for (auto x : l) if (c->part == x) return true;
            return false;
        };
        auto argWith = [&](std::initializer_list<const wchar_t*> l) -> const Chunk* {
            for (const Chunk* c : args) if (part(c, l)) return c;
            return nullptr;
        };
        auto nounIs = [&](const Chunk* c, std::initializer_list<const wchar_t*> l) {
            if (!c) return false;
            for (auto x : l) {
                const std::wstring_view w(x);
                if (!EndsWith(c->noun, w)) continue;
                const size_t st = c->noun.size() - w.size();
                if (w.size() == 1 && st > 0 && IsNounCh(c->noun[st - 1])) continue;
                return true;
            }
            return false;
        };

        // ---- 言う / 行く
        if ((bits & 1) && rv.size() >= 3 && rv[0] == L'い' && rv[1] == L'っ' && std::wstring_view(L"てたとち").find(rv[2]) != std::wstring_view::npos) {
            const bool k0 = at(L"行", 1), kn = !k0 && (kana() || (at(rv.substr(0, 1), 1) && j > 0 && t[j - 1] == L'と' && EndsWith(L_ + t.substr(0, j), L"てと")));
            if (k0 || kn) {
                view();
                const std::wstring_view rest = rv.substr(2);
                const std::wstring_view aft = rest.size() > 1 ? rest.substr(1) : RC; // after て / た
                const bool teF = rest[0] == L'て', taF = rest[0] == L'た';
                const bool motion = teF && StartsAny(aft, {L"き", L"くる", L"くれ", L"こ", L"もら", L"いただ", L"ほし", L"欲し", L"らっしゃ", L"来", L"帰"}) &&
                                    !StartsAny(aft, {L"もらえ", L"いただけ", L"くれな", L"くれま"});
                const bool request = teF && (aft.empty() || StartsAny(aft, {L"ね", L"くださ", L"下さ", L"くれ", L"もらえ", L"もらわ", L"いただけ", L"いただい", L"ほし", L"欲し", L"よ", L"いいよ", L"。"}));
                bool say = false;
                // 〜てと / 〜でと + 言う (待ってと言った): a quoted request
                if (!say && (EndsWith(LT, L"てと") || EndsWith(LT, L"んでと") || EndsWith(LT, L"いでと") || EndsWith(LT, L"てって"))) say = true;
                if (!say)
                    for (auto x : {L"ごめん", L"ごめんなさい", L"ありがとう", L"ございます", L"すみません", L"すいません", L"おめでとう", L"さようなら", L"おはよう", L"こんにちは", L"いただきます", L"好きだ", L"嫌いだ", L"大丈夫だ",
                                   L"だめだ", L"駄目だ", L"ダメだ", L"無理だ", L"嫌だ", L"いやだ", L"いいえ", L"よろしく", L"お願いします", L"頑張れ", L"がんばれ", L"お疲れ様", L"おかえり", L"ただいま"})
                        if (EndsWith(LT, std::wstring(x) + L"と") || EndsWith(LT, std::wstring(x) + L"って")) say = true;
                // 〜ないでって + 三回も + 言った: a quote, how often, the verb
                if (!say && k0 && taF && !cs.empty() && (cs.back().kind == Chunk::QTY || cs.back().kind == Chunk::ADVB)) {
                    size_t k = cs.size();
                    while (k > 0 && (cs[k - 1].kind == Chunk::QTY || cs[k - 1].kind == Chunk::ADVB)) --k;
                    if (k > 0) {
                        const std::wstring& q = cs[k - 1].s;
                        const bool tte = EndsWith(q, L"って"), to = !tte && EndsWith(q, L"と");
                        const size_t cut = tte ? 2 : 1;
                        const wchar_t b = q.size() > cut ? q[q.size() - cut - 1] : 0;
                        if ((tte || to) && q.size() >= cut + 3 && b && std::wstring_view(L"るただいうくすつむぶぐよねで").find(b) != std::wstring_view::npos && !AdvWord(q) &&
                            !EndsWith(q, L"っと")) say = true;
                    }
                }
                // 〜と + 母に + 言う: a quote, the person told, the verb
                if (!say && a1 && part(a1, {L"に", L"には", L"にも", L"から"}) && Told(a1->noun)) {
                    const size_t p = LT.rfind(a1->s);
                    std::wstring pre = p == std::wstring::npos ? std::wstring() : LT.substr(0, p);
                    while (!pre.empty() && pre.back() == L'、') pre.pop_back();
                    if (pre.size() >= 3 && ((pre.back() == L'と' && IsH(pre[pre.size() - 2])) || EndsWith(pre, L"って"))) say = true;
                }
                // 母に + 言って(おく) / 言った
                if (!say && k0 && a1 && part(a1, {L"に", L"には", L"にも", L"だけに"}) && Told(a1->noun)) {
                    const bool quoted = (StartsAny(aft, {L"と", L"か"}) && !StartsAny(aft, {L"から"})) || (taF && HasAnyWord(R_, {L"話し", L"伝え", L"教え", L"報告", L"説明", L"自慢", L"連絡", L"話す", L"内緒"}));
                    if (!motion && !quoted) say = true;
                }
                // 電話で + 言った, 英語で + 言ってみて: what one speaks with
                if (!say && k0 && a1 && a1 == args[0] && part(a1, {L"で", L"では", L"でも"}) && !StartsAny(aft, {L"きま", L"きた", L"くる", L"こよ", L"来"}) &&
                    (nounIs(a1, {L"電話", L"口", L"一言", L"言葉", L"大声", L"小声", L"小さい声", L"大きな声", L"敬語", L"方言", L"関西弁", L"冗談"}) ||
                     (a1->noun.size() >= 2 && a1->noun.size() <= 4 && a1->noun.back() == L'語' && a1->noun != L"物語" && IsK(a1->noun[a1->noun.size() - 2])))) say = true;
                // 母がよく + 言っていた: a person and no place
                bool place = false;
                for (const Chunk& c : cs) if (c.kind == Chunk::ARG && part(&c, {L"に", L"へ", L"まで", L"には", L"にも"}) && PlaceNoun(c.noun)) place = true;
                if (!say && a1 && !place && part(a1, {L"が", L"の", L"は", L"も"}) && Told(a1->noun) &&
                    StartsAny(rest, {L"てい", L"てた", L"てる", L"てまし", L"ておら", L"ておっ", L"てて"})) {
                    size_t e = 0;
                    while (e < RC.size() && IsNounCh(RC[e])) ++e;
                    const std::wstring n(RC.substr(0, e));
                    const uint32_t cl = n.empty() ? 0 : ClassOfEnd(n);
                    if (!(cl & (L | F | T | E))) say = true;
                }
                // 〜とおり / 〜ように after it, or something said before (さっき言った, 前にも言ったけど)
                if (!say && taF && !place && StartsAny(aft, {L"とおり", L"通り", L"ように"})) say = true;
                if (!say && taF && !place && adv({L"さっき", L"何度も", L"何回も"}) && StartsAny(aft, {L"はず", L"でしょ", L"じゃ", L"じゃん", L"のに"}) && k0) say = true;
                // a request to be told: 〜前までに + 言って, もう一度 + 言って, 遠慮なく言って, 困ったら言って
                auto endsPart = [&](std::initializer_list<std::wstring_view> l) { for (auto x : l) if (EndsWith(LT, x)) return true; return false; };
                if (!say && !place && request && k0) {
                    if (adv({L"遠慮なく", L"気軽に", L"もう一度", L"もう一回", L"はっきり"}) ||
                        endsPart({L"遠慮なく", L"遠慮せずに", L"気軽に", L"もう一度", L"もう一回", L"もういちど", L"はっきり", L"正直に", L"大きな声で", L"大声で", L"日本語で", L"英語で",
                                  L"前もって", L"事前に", L"あらかじめ", L"一言", L"ひとこと", L"何でも", L"なんでも", L"いつでも"}))
                        say = true;
                    // (三日前までに, 一か月前に: a notice is given days ahead)
                    if (!say && endsPart({L"日前に", L"日前までに", L"週間前に", L"週間前までに", L"か月前に", L"か月前までに", L"ヶ月前に", L"ヶ月前までに", L"カ月前に", L"カ月前までに",
                                          L"前日に", L"前日までに", L"前の日に", L"前の日までに", L"当日までに"}))
                        say = true;
                    // a condition that calls for a word (足りなかったら言って, 遅くなるなら先に言って)
                    if (!say && (pred || a1)) {
                        const std::wstring c = pred ? pred->s : a1->s;
                        const bool nara = EndsWith(c, L"なら") || EndsWith(c, L"ときは") || EndsWith(c, L"時は") || EndsWith(c, L"場合は");
                        const bool tara = EndsWith(c, L"たら") || EndsWith(c, L"だら") || EndsWith(c, L"れば") || EndsWith(c, L"けば") || EndsWith(c, L"ければ");
                        size_t real = 0; // (times are no arguments)
                        for (const Chunk* x : args) if (!(ClassOfEnd(x->noun) & T)) ++real;
                        if ((nara || (tara && !adv({L"先に"}) && !EndsWith(LT, L"先に"))) && real <= 1 &&
                            HasAny(LT, {L"欲し", L"ほし", L"食べた", L"飲みた", L"困", L"分から", L"わから", L"気にな", L"足りな", L"たりな", L"すぎ", L"過ぎ", L"不明", L"質問", L"都合",
                                        L"無理", L"問題", L"不安", L"心配", L"遅", L"おそ", L"来られ", L"来れ", L"行けな", L"行かれな", L"痛", L"必要", L"手伝", L"変更", L"キャンセル",
                                        L"嫌", L"いや", L"壊れ", L"見つ", L"決ま", L"できた", L"出来た", L"間に合わ", L"何か", L"なにか", L"なんか", L"具合", L"疲れ", L"寒", L"眠",
                                        L"つら", L"辛", L"苦し", L"なくな", L"無くな", L"違", L"聞こえ", L"見えな", L"休", L"抜け", L"辞め", L"やめ", L"用があ", L"用事"}))
                            say = true;
                    }
                }
                // 名前を + 言って: 行く takes を only for a way
                if (!say && k0 && a1 && a1->part == L"を" && !motion && !nounIs(a1, {L"道", L"山道", L"夜道", L"坂道", L"雪道", L"上", L"先", L"右側", L"左側", L"海", L"空", L"中", L"前",
                                                                                      L"後", L"後ろ", L"通り", L"橋", L"歩道", L"街道", L"廊下", L"線", L"沿い", L"側"}) &&
                    HasAny(a1->noun, {L"名前", L"こと", L"事", L"文句", L"冗談", L"お礼", L"本音", L"わがまま", L"悪口", L"嘘", L"うそ", L"寝言", L"お世辞", L"意見", L"感想",
                                      L"理由", L"要望", L"希望", L"愚痴", L"無理", L"皮肉", L"独り言", L"何", L"挨拶", L"言葉", L"番号", L"住所", L"ありがとう", L"もの"}))
                    say = true;
                if (!say && k0 && a1 && !place && !motion && part(a1, {L"は", L"も", L"を"}) && (nounIs(a1, {L"こと", L"事"}) || EndsWith(a1->noun, L"のこと")) && !argWith({L"に", L"へ", L"まで"})) say = true;
                if (say && Set(j, L"言", i, 1, L"say")) return true;
                // 納得の + いく, 満足 + いく are Kana verbs
            }
        }
        if ((bits & 1) && rv.size() >= 2 && rv[0] == L'い' && std::wstring_view(L"くかきけっ").find(rv[1]) != std::wstring_view::npos && at(L"行", 1)) {
            LT = L_ + t.substr(0, j);
            for (auto x : {L"納得の", L"納得が", L"納得", L"満足の", L"満足が", L"満足に", L"合点が", L"がてんが", L"うまく", L"上手く", L"思い通りに", L"思いどおりに", L"思うように", L"とんとん拍子に"})
                if (EndsWith(LT, x) && Set(j, rv.substr(0, 1), i, 1, L"iku")) return true;
        }
        // ---- いい, みたい, とはいっても, 着ない
        if (bits & 2) {
            const bool cut = rv == L"いい" && StartsAny(RV, {L"そう", L"らし"}); // (いい|そうだ as two clauses)
            if ((cut || StartsAny(rv, {L"いいそう", L"いいらし"})) && at(L"言", 1)) {
                view();
                const bool person = a1 && a1->part != L"で" && (Told(a1->noun) || (ClassOfEnd(a1->noun) & P));
                static constexpr std::wstring_view kEnds[] = {L"で", L"でも", L"ても", L"と", L"ば", L"たら", L"だら", L"のが", L"ほうが", L"方が", L"は", L"も", L"が"};
                bool good = false;
                for (auto e : kEnds) if (EndsWith(LT, e)) good = true;
                const std::wstring_view af = cut ? RV.substr(2) : rv.substr(4).empty() ? RV : rv.substr(4);
                if (good && !person && !StartsAny(af, {L"な", L"に"}) && Set(j, rv.substr(0, 1), i, 1, L"ii")) return true;
            }
            if (StartsAny(rv, {L"いいそう"}) && kana()) {
                view();
                const std::wstring_view af = rv.substr(4).empty() ? RV : rv.substr(4);
                if (a1 && part(a1, {L"が", L"は", L"も", L"なら", L"の"}) && (Told(a1->noun) || (ClassOfEnd(a1->noun) & P)) && StartsAny(af, {L"な"}) &&
                    HasAny(R_, {L"こと", L"事", L"セリフ", L"台詞", L"言葉", L"話", L"冗談"}) && Set(j, L"言", i, 1, L"iisou")) return true;
            }
            if (rv.substr(0, 3) == L"みたい" && (at(L"診", 1) || at(L"見", 1) || at(L"観", 1))) {
                view();
                if (!cs.empty() && !cs.back().comma && (cs.back().kind == Chunk::ATTR || cs.back().kind == Chunk::PRED)) {
                    const std::wstring& s = cs.back().s;
                    bool kj = false;
                    for (wchar_t c : s) if (IsK(c)) kj = true;
                    const bool verb = HasAny(std::wstring_view(s).substr(s.size() >= 3 ? s.size() - 3 : 0), {L"かった", L"てた", L"てる", L"いる", L"いた", L"った", L"んだ", L"ない", L"れた", L"れる", L"した", L"する"});
                    if ((EndsWith(s, L"た") || EndsWith(s, L"だ") || EndsWith(s, L"る") || EndsWith(s, L"ない")) && (kj || verb) && s != L"また" && s != L"まだ" && s != L"ただ" &&
                        Set(j, rv.substr(0, 1), i, 1, L"mitai")) return true;
                }
            }
            if (rv.substr(0, 4) == L"いっても" && (at(L"入", 1) || at(L"行", 1) || at(L"言", 1))) {
                LT = L_ + t.substr(0, j);
                if ((EndsWith(LT, L"とは") || EndsWith(LT, L"そうは")) && Set(j, rv.substr(0, 1), i, 1, L"toha")) return true;
            }
            if (rv.substr(0, 5) == L"はいっても" && at(L"入", 2)) {
                LT = L_ + t.substr(0, j);
                if ((LT == L"と" || EndsWith(LT, L"、と") || EndsWith(LT, L"。と")) && Set(j, rv.substr(0, 2), i, 2, L"toha")) return true;
            }
            if (rv.substr(0, 3) == L"きない" && at(L"機内", 3)) {
                view();
                const std::wstring_view af = rv.substr(3);
                const bool partAfter = af.empty() || StartsAny(af, {L"で", L"に", L"は", L"の", L"へ", L"を", L"が", L"も", L"から", L"まで", L"しょく"});
                bool wear = !partAfter || EndsWith(LT, L"を");
                for (const Chunk& c : cs) if ((c.kind == Chunk::ARG || c.kind == Chunk::BARE) && (ClassOfEnd(c.noun) & C)) wear = true;
                if (!wear && adv({L"めったに", L"滅多に", L"全然", L"あまり", L"ほとんど", L"一度も", L"まったく", L"もう"}) && StartsAny(af, {L"の", L"から", L""})) wear = true;
                if (wear) {
                    std::wstring o = t.substr(0, j) + L"着ない" + std::wstring(af);
                    if (o != t) { *out = o; why = L"kinai"; return true; }
                }
            }
            // 化して without と (高齢化して is one word): 貸して
            if (rv.size() >= 3 && rv[0] == L'か' && std::wstring_view(L"さしすせそ").find(rv[1]) != std::wstring_view::npos && at(L"化", 1)) {
                LT = L_ + t.substr(0, j);
                const wchar_t lb = LT.empty() ? 0 : LT.back();
                // (after a noun 〜化する is one word, デジタル化して: only after what one lends)
                bool lent = lb != L'と' && lb != L'に' && !IsNounCh(lb);
                if (!lent && IsNounCh(lb) && lb != L'化')
                    for (auto x : {L"ペン", L"ノート", L"テント", L"マンガ", L"カメラ", L"タオル", L"ハンカチ", L"ライター", L"ゲーム", L"ソフト", L"CD", L"DVD", L"本", L"傘", L"辞書", L"漫画", L"お金",
                                   L"車", L"自転車", L"充電器", L"消しゴム", L"教科書", L"服", L"手", L"鍵", L"部屋", L"定規", L"電話", L"スマホ", L"パソコン", L"着物", L"上着", L"帽子", L"今度"})
                        if (EndsWith(LT, x)) lent = true;
                if (lent && Set(j, L"貸", i, 1, L"kasu")) return true;
            }
            // 長けた without に: 炊けた
            if (StartsAny(rv, {L"たけた", L"たけて", L"たける", L"たけない", L"たけま", L"たけそう"}) && at(L"長", 1)) {
                LT = L_ + t.substr(0, j);
                if (!EndsWith(LT, L"に") && !EndsWith(LT, L"も") && Set(j, L"炊", i, 1, L"taku")) return true;
            }
        }
        // ---- 買える / 帰る / 変える / 飼う
        if ((bits & 4) && rv.size() >= 3 && rv[0] == L'か' && rv[1] == L'え') {
            const bool home = at(L"帰", 2);
            const bool change = !home && (at(L"変", 1) || at(L"替", 1) || at(L"換", 1));
            const bool buy = !home && !change && at(L"買", 1);
            if (home || change || buy) {
                view();
                const std::wstring_view tail = rv.substr(2);
                const Chunk* obj = argWith({L"を"});
                const Chunk* de = argWith({L"で", L"では", L"でも"});
                const Chunk* ni = argWith({L"に", L"へ", L"には", L"にも"});
                const Chunk* ga = argWith({L"が", L"は", L"も"});
                const bool settings = has({L"プラン", L"設定", L"パスワード", L"住所", L"名義", L"予約", L"日時", L"座席", L"席", L"色", L"名前", L"契約", L"機種", L"電球", L"電池", L"タイヤ",
                                           L"シフト", L"予定", L"日程", L"暗証番号", L"アイコン", L"壁紙", L"髪型", L"担当", L"時間", L"両替", L"口座", L"背景"});
                const bool potential = StartsAny(tail, {L"る", L"た", L"ない", L"なかっ", L"ます", L"ませ", L"まし", L"て", L"そう"});
                static const Words shop = ParseEvidence(
                    L"で:#円 どこ どこか ここ そこ ネット 通販 店 お店 コンビニ スーパー 百均 アプリ サイト セール 安値 定価 現地 空港 海外 オンライン メルカリ フリマ 売店 自販機 ドラッグストア "
                    L"ホームセンター デパート 薬局 免税店 窓口 券売機 会場 値段 価格 半額 市場 本屋 書店 直売所 専門店 #割引 オンラインショップ ショップ 楽天 アマゾン 駅 キオスク 道の駅 "
                    L"モール アウトレット 量販店|が:");
                static const Words goods = ParseEvidence(
                    L"が:@C チケット 本 商品 土地 家 靴 グッズ 限定品 切符 薬 ケーキ パン 新車 車 マンション お土産 弁当 お弁当 野菜 米 マスク ゲーム ソフト 化粧品 雑誌 指定席 飲み物 "
                    L"お菓子 バッグ 財布 時計 家具 家電 食材 もの 物 やつ 券 チケット代 花 水 ビール お酒");
                const bool changed = change && (StartsAny(tail, {L"て", L"たら", L"たい"}) || StartsAny(RV, {L"もら", L"くれ", L"いただ"})); // (店で替えてもらう)
                if ((home || (change && !changed)) && potential && !obj && !settings && !(home && has({L"タクシー", L"電車", L"バス"}))) {
                    if (de && NounMatch(shop, de->noun, DE)) { if (Set(j, L"買", i, 1, L"kaeru-buy")) return true; }
                    else if (ga && ga->part != L"は" && NounMatch(goods, ga->noun, GA) && !ni) { if (Set(j, L"買", i, 1, L"kaeru-buy2")) return true; }
                    else if ((adv({L"安く", L"高く"}) || EndsWith(LT, L"安く")) && !ni) { if (Set(j, L"買", i, 1, L"kaeru-buy3")) return true; }
                }
                // を ... に + かえる: 変える; 払い / もの / 別の〜 + に
                if (home && !StartsAny(tail, {L"ら", L"り", L"っ", L"ろ", L"し", L"す", L"せ"}) && !(StartsAny(tail, {L"さ"}) && !StartsAny(tail, {L"させ"}))) {
                    bool ch = false;
                    if (obj && !nounIs(obj, {L"道", L"家路", L"夜道", L"帰り道", L"坂道", L"雨の中", L"中"})) ch = true;
                    if (!ch && a1 && a1 == ni && a1->noun.size() >= 2) {
                        const std::wstring& nn = a1->noun;
                        const bool homey = nounIs(a1, {L"家", L"うち", L"実家", L"自宅", L"国", L"田舎", L"地元", L"故郷", L"寮", L"部屋", L"日本", L"祖国", L"ホテル", L"宿", L"会社", L"学校",
                                                       L"席", L"巣", L"星", L"ところ", L"もと", L"元", L"東京", L"大阪", L"沖縄", L"北海道", L"マンション", L"アパート", L"旅館"});
                        for (auto x : {L"払い", L"もの", L"物", L"やつ", L"タイプ", L"プラン", L"方式", L"製", L"用", L"色", L"式", L"型", L"番", L"派", L"方法", L"スマホ", L"ペイ", L"カード"})
                            if (EndsWith(nn, x)) ch = true;
                        if (!ch && !homey) {
                            // 別の / 違う / 新しい + noun + に
                            const size_t p = LT.rfind(a1->s);
                            const std::wstring pre = p == std::wstring::npos ? std::wstring() : LT.substr(0, p);
                            for (auto x : {L"別の", L"他の", L"ほかの", L"違う", L"新しい", L"安い", L"大きい", L"小さい", L"もっと"}) if (EndsWith(pre, x) || EndsWith(nn, x)) ch = true;
                            for (auto x : {L"別の", L"他の", L"違う", L"新しい", L"安い", L"大きい", L"小さい"}) if (nn.compare(0, std::wstring_view(x).size(), x) == 0) ch = true;
                        }
                        if (homey) ch = false;
                    }
                    // (スマホに変えたら ... もっと早く変えれば: the same verb already in the sentence)
                    if (!ch && !ni && !de && HasAny(L_, {L"変え", L"替え", L"乗り換え"}) && StartsAny(tail, {L"れば"})) ch = true;
                    if (ch && Set(j, L"変", i, 1, L"kaeru-change")) return true;
                }
                // 間に合うように / 電車で / 家に + 帰る
                if ((change || buy) && !obj && StartsAny(tail, {L"る", L"り", L"れ", L"ろ", L"っ"}) && !StartsAny(tail, {L"るよう", L"れる"})) {
                    bool go = false;
                    for (auto x : {L"間に合うように", L"暗くなる前に", L"明るいうちに", L"暗いうちに", L"まっすぐ", L"歩いて", L"急いで", L"走って", L"定時で", L"定時に"}) if (EndsWith(LT, x)) go = true;
                    if (!go && de && nounIs(de, {L"電車", L"バス", L"タクシー", L"車", L"自転車", L"歩き", L"徒歩", L"新幹線", L"飛行機", L"終電", L"始発", L"夜行バス"})) go = true;
                    if (!go && ni && nounIs(ni, {L"家", L"うち", L"実家", L"自宅", L"国", L"田舎", L"地元", L"故郷", L"寮", L"祖国"})) go = true;
                    if (go && Set(j, L"帰", i, 2, L"kaeru-home")) return true;
                }
            }
        }
        if ((bits & 4) && rv.size() >= 2 && rv[0] == L'か' && std::wstring_view(L"うっいわおえ").find(rv[1]) != std::wstring_view::npos &&
            (at(L"買", 1) || (rv[1] == L'え' && (at(L"変", 1) || at(L"帰", 2))))) {
            view();
            bool keep = false, shop = false;
            for (const Chunk* c : args) {
                if (part(c, {L"で"}) && (ClassOfEnd(c->noun) & (F | L)) && !nounIs(c, {L"家", L"うち", L"実家", L"自宅", L"学校", L"田舎"})) shop = true;
                if (part(c, {L"で"}) && (EndsWith(c->noun, L"円") || nounIs(c, {L"ペットショップ", L"ホームセンター", L"ネット"}))) shop = true;
                if ((part(c, {L"を", L"が", L"は", L"も", L"なら", L"って"}) || c->kind == Chunk::BARE) && (ClassOfEnd(c->noun) & A)) keep = true;
            }
            const Chunk* obj = argWith({L"を"});
            if (obj && !(ClassOfEnd(obj->noun) & A)) keep = false; // (猫が好きな友達に|餌を|買う)
            // (犬と猫、|飼うなら: an animal named before)
            if (keep && !shop && !StartsAny(rv, {L"かえるまで"}) && Set(j, L"飼", i, 1, L"kau-animal")) return true;
        }
        // ---- 着る / 来る, 着く / 付く
        if ((bits & 8) && rv.size() >= 2 && rv[0] == L'き' && at(L"来", 1) && (view(), !te)) {
            const std::wstring_view f = rv.substr(1);
            const bool neg = StartsAny(f, {L"てな", L"ていな", L"ていませ", L"てませ"});
            bool wear = false;
            for (const Chunk* c : args) {
                if (!(ClassOfEnd(c->noun) & C)) continue;
                if (c->part == L"を") wear = true;
                if ((c->part == L"は" || c->part == L"も" || (c->kind == Chunk::BARE)) && StartsAny(f, {L"て", L"た", L"ない", L"る", L"ず", L"れ", L"られ", L"よう"})) wear = true;
            }
            bool goes = false;
            for (const Chunk* c : args) if (part(c, {L"へ", L"から", L"まで"}) || (part(c, {L"に"}) && PlaceNoun(c->noun))) goes = true;
            // (clothing earlier in the sentence and still not worn)
            if (!wear && neg && !goes && adv({L"一度も", L"まだ", L"全然", L"結局", L"あまり", L"ほとんど", L"一回も"})) {
                for (const Chunk& c : cs) if ((c.kind == Chunk::ARG || c.kind == Chunk::BARE || c.kind == Chunk::GEN) && (ClassOfEnd(c.noun) & C)) wear = true;
                if (!args.empty() && args[0]->kind == Chunk::ARG && part(args[0], {L"が"}) && !(ClassOfEnd(args[0]->noun) & C)) wear = false;
            }
            // 着た|着物, 着ていく|服, and 七五三の着物は … 着たもの
            if (!wear && !goes && AttrForm(rv)) {
                size_t e = 0;
                while (e < RC.size() && IsNounCh(RC[e])) ++e;
                if (e > 0 && (ClassOfEnd(std::wstring(RC.substr(0, e))) & C)) wear = true;
                if (!wear && StartsAny(RC, {L"もの", L"物", L"やつ"}) && rv != L"きて") {
                    for (const Chunk& c : cs) if ((c.kind == Chunk::ARG || c.kind == Chunk::BARE) && part(&c, {L"は", L"も", L"って", L""}) && (ClassOfEnd(c.noun) & C)) wear = true;
                }
            }
            if (wear && !Purpose(LT) && Set(j, L"着", i, 1, L"kiru")) return true;
        }
        if ((bits & 8) && rv.size() >= 2 && rv[0] == L'き' && at(L"着", 1) && Purpose(L_ + t.substr(0, j)) &&
            !StartsAny(rv, {L"きていく", L"きていき", L"きていっ", L"きていけ", L"きていこ", L"きてく", L"きてっ"})) {
            size_t e = 0;
            while (e < RC.size() && IsNounCh(RC[e])) ++e;
            if (!(e > 0 && AttrForm(rv) && (ClassOfEnd(std::wstring(RC.substr(0, e))) & C)) && Set(j, L"来", i, 1, L"kuru-purpose")) return true;
        }
        if ((bits & 8) && rv.size() >= 2 && rv[0] == L'き' && std::wstring_view(L"たてま").find(rv[1]) != std::wstring_view::npos && at(L"着", 1)) {
            view();
            const size_t k = cs.size();
            if (a1 && a1 == args[0] && part(a1, {L"が", L"も"}) && (ClassOfEnd(a1->noun) & P) && !argWith({L"を"}) && k >= 2 && a1 == &cs[k - 1] && cs[k - 2].kind == Chunk::ATTR &&
                (EndsWith(cs[k - 2].s, L"着た") || EndsWith(cs[k - 2].s, L"着ている") || EndsWith(cs[k - 2].s, L"着てる")) && !(AttrForm(rv) && !RC.empty() && IsNounCh(RC[0])) &&
                Set(j, L"来", i, 1, L"kuru")) return true;
        }
        if ((bits & 8) && rv.size() >= 3 && rv[0] == L'つ' && std::wstring_view(L"いくきけか").find(rv[1]) != std::wstring_view::npos &&
            (at(L"付", 1) || kana())) {
            view();
            const std::wstring_view f = rv.substr(1);
            const Chunk* obj = argWith({L"を"});
            const Chunk* ga = argWith({L"が", L"は", L"も"});
            const std::wstring_view af = f == L"いて" ? RC : (f.substr(0, 2) == L"いて" ? f.substr(2) : std::wstring_view());
            const bool te2 = f.substr(0, 2) == L"いて";
            const bool potential = StartsAny(f, {L"けば", L"けた", L"けな", L"けそ", L"ける", L"けま"});
            const bool plain = StartsAny(f, {L"いた", L"く", L"き", L"かな", L"いて"}) || potential;
            bool ar = false;
            if (!obj && plain) {
                if (a1 && part(a1, {L"に", L"には", L"へ"}) && (ClassOfEnd(a1->noun) & (L | F)) && !Told(a1->noun) &&
                    (!te2 || StartsAny(af, {L"から", L"すぐ", L"いな", L"な", L"しま", L"みた", L"みる", L"早々", L"間もな", L"一息", L"、すぐ"})) &&
                    !(ga && !(ClassOfEnd(ga->noun) & (P | T))))
                    ar = true;
                static const Words when = ParseEvidence(L"に:#時 #分 #日 #時半 #時頃 #時ごろ #時間前 #分前 #日前 #時前 #時過ぎ 前 時 分 朝 夕方 夜 昼 昼過ぎ 午前中 午後 深夜 早朝 ごろ 頃 時間 時刻 定刻 半 夜中 明け方 今日中 時間通り 時間どおり");
                const bool timed = a1 && part(a1, {L"に", L"までに", L"までには", L"には", L"ごろに", L"頃に"}) && NounMatch(when, a1->noun, NI);
                bool timed2 = timed;
                if (!timed2 && a1 && a1->kind == Chunk::ARG && a1->noun.size() >= 2 && part(a1, {L"に", L"までに", L"までには"}) && a1->noun.back() == L'前') timed2 = true;
                // (a clock time: 三時に|着いて; 午前中について and the like is the particle)
                bool clock = false;
                if (a1) {
                    const std::wstring& nn = a1->noun;
                    for (size_t q = 0; q + 1 < nn.size(); ++q) if (IsNumCh(nn[q]) && (nn[q + 1] == L'時' || nn[q + 1] == L'分' || nn[q + 1] == L'日') && nn.size() - q <= 6) clock = true;
                }
                if (!ar && timed2 && (!ga || (ClassOfEnd(ga->noun) & (P | T | L))) && !(ga && ga->part == L"が" && !(ClassOfEnd(ga->noun) & P)) &&
                    (!te2 || clock || StartsAny(af, {L"から", L"すぐ", L"いな", L"しま", L"いる", L"いた"})))
                    ar = true;
                static const Words comer = ParseEvidence(L"が:来客 荷物 電車 バス 客 お客さん お客様 飛行機 船 手紙 便 宅配便 新幹線 タクシー フェリー 救急車 メール ゲスト 参加者 一行 先方 業者 小包 "
                                                         L"両親 友達 みんな 全員");
                if (!ar && ga && ga == a1 && NounMatch(comer, ga->noun, GA) && !StartsAny(f, {L"いてい", L"いてる", L"いてて"}) && ga->part != L"も" &&
                    (StartsAny(f, {L"いたら", L"いた", L"く", L"き", L"いてから", L"かな"})))
                    ar = true;
                if (!ar && !ga && (args.empty() || (a1 && ((ClassOfEnd(a1->noun) & (L | F | T)) || a1->part == L"より"))) &&
                    (adv({L"すんなり", L"無事に", L"無事", L"早く", L"早めに"}) || EndsWith(LT, L"時間通りに") || EndsWith(LT, L"予定より早く")) &&
                    (potential || StartsAny(f, {L"いた", L"いて", L"き"})) && !StartsAny(f, {L"きあ", L"きま"}))
                    ar = true;
            }
            // 今|着いた|ところ
            if (!ar && !obj && !ga && args.empty() && f == L"いた" && StartsAny(RC, {L"ところ", L"とこ", L"ばかり", L"ばっか"}) &&
                (cs.empty() || adv({L"今", L"いま", L"さっき", L"ちょうど", L"やっと", L"ようやく", L"たった今"}) || EndsWith(LT, L"今") || EndsWith(LT, L"ちょうど") || EndsWith(LT, L"たった今")))
                ar = true;
            if (ar && Set(j, L"着", i, 1, L"tsuku")) return true;
        }
        if ((bits & 8) && rv.size() >= 2 && rv[0] == L'つ' && std::wstring_view(L"いくきけか").find(rv[1]) != std::wstring_view::npos && at(L"着", 1)) {
            view();
            static const Words adds = ParseEvidence(
                L"が:残業代 手当 利子 利息 ポイント 値段 値 特典 おまけ 保証 味 色 傷 汚れ しみ シミ 染み 自信 力 体力 筋肉 筋力 嘘 知識 癖 くせ 火 電気 決着 見当 予想 差 におい 匂い 臭い 跡 めど 目処 都合 けり "
                L"区切り 説明 スープ サラダ デザート ドリンク 条件 名前 折り目 焦げ目 寝癖 泥 ほこり 埃 虫 弾み はずみ 勢い 踏ん切り 格好 かっこ");
            const Chunk* ga = argWith({L"が", L"は", L"も"});
            if (ga && NounMatch(adds, ga->noun, GA) && Set(j, rv.substr(0, 1), i, 1, L"tsuku-add")) return true;
        }
        // ---- しまう: 閉まる takes no を and no place + に
        if ((bits & 64) && rv.size() >= 3 && rv.substr(0, 2) == L"しま" && (rv[2] == L'っ' || rv[2] == L'わ' || rv[2] == L'う' || rv[2] == L'い' || rv[2] == L'え' || rv[2] == L'お') && at(L"閉", 1)) {
            view();
            const bool timed = a1 && ((ClassOfEnd(a1->noun) & T) || EndsWith(a1->noun, L"時") || EndsWith(a1->noun, L"分") || EndsWith(a1->noun, L"半") || EndsWith(a1->noun, L"前"));
            if ((argWith({L"を"}) || (a1 && part(a1, {L"に", L"へ", L"にも"}) && !timed)) && Set(j, rv.substr(0, 1), i, 1, L"shimau")) return true;
        }
        // ---- 担当が変わる
        if ((bits & 4) && rv.size() >= 3 && rv[0] == L'か' && rv[1] == L'わ' && std::wstring_view(L"るっりら").find(rv[2]) != std::wstring_view::npos && at(L"代", 1)) {
            view();
            if (a1 && part(a1, {L"が", L"は", L"も"}) && nounIs(a1, {L"担当"}) && Set(j, L"変", i, 1, L"kawaru")) return true;
        }
        // ---- 漬ける, 漬かる
        if ((bits & 32768) && rv.size() >= 3 && rv[0] == L'つ' && ((rv[1] == L'け' && (kana() || at(L"付", 1) || at(L"着", 1))) || (rv[1] == L'か' && (kana() || at(L"使", 1))))) {
            static const Words food = ParseEvidence(
                L"をがはも:肉 豚肉 鶏肉 牛肉 鶏むね肉 むね肉 もも肉 魚 鮭 サバ 鯖 刺身 まぐろ マグロ きゅうり キュウリ なす ナス 茄子 大根 白菜 キャベツ 人参 にんじん 野菜 梅 梅干し らっきょう キムチ 漬物 ぬか漬け "
                L"かぶ カブ 卵 ゆで卵 味玉 豆腐 チーズ 生姜 しょうが 玉ねぎ 唐揚げ 浅漬け いくら イクラ");
            static const Words bath = ParseEvidence(L"に:たれ タレ 漬けだれ 塩水 塩麹 塩こうじ 味噌 みそ ぬか ぬか床 醤油 しょうゆ 甘酢 酢 調味液 麺つゆ めんつゆ 白だし ヨーグルト 酒 焼酎 みりん 味噌床 キムチの素 液");
            view();
            const std::wstring_view f = rv.substr(1);
            if (rv[1] == L'け' && CollocationTable::ConjOk(L'1', rv.substr(2), 1)) {
                bool longTime = adv({L"一晩", L"しばらく", L"半日", L"一日", L"丸一日"});
                for (const Chunk* c : args) if (c->kind == Chunk::QTY && HasAny(c->s, {L"時間", L"日", L"晩", L"週間", L"分"})) longTime = true;
                for (const Chunk* c : args) if ((c->kind == Chunk::BARE || part(c, {L"は", L"も"})) && HasAny(c->noun, {L"一晩", L"半日", L"数日"})) longTime = true;
                const std::wstring_view af = f.substr(0, 2) == L"けて" ? (f.size() > 2 ? f.substr(2) : RC) : std::wstring_view();
                const bool keep = StartsAny(af, {L"おく", L"おい", L"おけ", L"おき", L"お", L"置"}) || StartsAny(f, {L"けこ", L"け込"});
                const Chunk* obj = argWith({L"を"});
                const Chunk* ni = argWith({L"に", L"には"});
                const bool inBath = ni && NounMatch(bath, ni->noun, NI);
                bool eat = false;
                for (const Chunk* c : args) if (NounMatch(food, c->noun, WO | GA) && part(c, {L"を", L"は", L"も", L"が", L""})) eat = true;
                const bool soft = HasAnyWord(R_, {L"柔らか", L"やわらか", L"味がしみ", L"味が染み", L"味がつ", L"食べ頃", L"おいし", L"美味し", L"焼く", L"焼き", L"揚げ", L"塩抜き"});
                if (((inBath && (longTime || keep) && !(obj && !eat)) || (longTime && eat && (!ni || inBath)) || (longTime && !obj && !ni && keep && soft)) &&
                    Set(j, L"漬", i, 1, L"tsukeru")) return true;
            } else if (rv[1] == L'か' && CollocationTable::ConjOk(L'r', rv.substr(2), 1) && !StartsAny(rv, {L"つかれ", L"つから"})) {
                const Chunk* ga = argWith({L"が"});
                if (ga && ga == a1 && NounMatch(food, ga->noun, GA) && StartsAny(rv, {L"つかっ", L"つかる", L"つかり"}) && Set(j, L"漬", i, 1, L"tsukaru")) return true;
            }
        }
        // ---- 鳴る (from Kana): a thing that rings + が, nothing it becomes
        if ((bits & 32) && rv.size() >= 2 && rv[0] == L'な' && std::wstring_view(L"るらりっ").find(rv[1]) != std::wstring_view::npos) {
            static const Words ring = ParseEvidence(
                L"が:電話 携帯 目覚まし 目覚まし時計 アラーム チャイム ベル 呼び鈴 ブザー サイレン 警報 警報機 警報器 非常ベル インターホン インターフォン 着信音 通知音 鐘 鈴 風鈴 太鼓 笛 ホイッスル "
                L"汽笛 クラクション 雷 お腹 おなか 腹 ピアノ ギター 鍵盤 弦 コード スピーカー 楽器 ラッパ タイマー 電子音 防犯ブザー オルガン 着信 除夜の鐘 音 アラート 通知");
            const bool forms = CollocationTable::ConjOk(L'r', rv.substr(1), 1) && !StartsAny(rv, {L"ならば", L"なり", L"なら、"}) && rv != L"なら" && rv != L"なっ";
            if (forms && kana()) {
                view();
                bool ok = a1 && a1 == args[0] && (part(a1, {L"が", L"は", L"も", L"の"}) || (a1->kind == Chunk::BARE && a1->comma && rv[1] == L'ら')) && NounMatch(ring, a1->noun, GA) && !te &&
                          !(a1->kind == Chunk::GEN && !AttrForm(rv));
                if (!ok && a1 && args.size() >= 2 && args[0]->kind == Chunk::QTY && a1 == args[1] && part(a1, {L"が"}) && NounMatch(ring, a1->noun, GA) && rv[1] == L'ら') ok = true;
                for (const Chunk* c : advs) {
                    if (c->kind == Chunk::QTY) continue;
                    if (AdjKu(c->s)) ok = false; // (大きくなる, うるさくなる)
                    if (EndsWith(c->s, L"に") && !HasAny(c->s, {L"急に", L"一斉に", L"夜中に", L"同時に", L"最後に", L"最初に"}) && !(HasAny(c->s, {L"きれいに", L"上手に"}) && rv[1] == L'ら')) ok = false;
                }
                // (音 of its own goes with many adverbs: 音が|しなくなる, 音が|小さくなる)
                if (ok && a1->noun.size() >= 1 && EndsWith(a1->noun, L"音") && !EndsWith(a1->noun, L"着信音") && !EndsWith(a1->noun, L"通知音") && !EndsWith(a1->noun, L"電子音") && !advs.empty()) ok = false;
                if (ok && Set(j, L"鳴", i, 1, L"naru")) return true;
            }
            // 鳴って of something without a sound (礼儀がなってない)
            if (rv.substr(0, 3) == L"なって" && at(L"鳴", 1)) {
                view();
                if (a1 && part(a1, {L"が", L"は", L"も"}) && nounIs(a1, {L"礼儀", L"しつけ", L"躾", L"マナー", L"態度", L"基本", L"言葉遣い", L"教育", L"指導", L"口の利き方", L"挨拶", L"基礎"}) &&
                    Set(j, rv.substr(0, 1), i, 1, L"nattenai")) return true;
            }
        }
        if ((bits & 32) && rv.size() >= 3 && rv[0] == L'な' && rv[1] == L'ら' && at(L"鳴", 1) && std::wstring_view(L"しすさせそ").find(rv[2]) != std::wstring_view::npos) {
            view();
            if (a1 && part(a1, {L"を", L"に", L"は", L"も"}) && nounIs(a1, {L"靴", L"新しい靴", L"目", L"体", L"身体", L"からだ", L"肌", L"水", L"環境", L"犬", L"猫", L"ペット", L"エンジン",
                                                                            L"足", L"手", L"舌", L"寒さ", L"暑さ", L"肩", L"馬"}) &&
                Set(j, L"慣", i, 1, L"narasu")) return true;
            if (!argWith({L"を"}) && !EndsWith(LT, L"と") && has({L"靴", L"革靴", L"ブーツ", L"スパイク", L"グローブ", L"ハイヒール"}) && !has({L"鈴", L"ベル", L"チャイム", L"音", L"ブザー", L"笛", L"指"}) &&
                Set(j, L"慣", i, 1, L"narasu")) return true;
        }
        // ---- 閉めの作業 / 締めのラーメン
        if ((bits & 64) && rv.substr(0, 3) == L"しめの" && (at(L"締", 1) || at(L"閉", 1) || kana())) {
            const std::wstring_view nx = rv.size() > 3 ? rv.substr(3) : RV;
            view();
            if (StartsAny(nx, {L"挨拶", L"あいさつ", L"言葉", L"ことば", L"一言", L"ひとこと", L"ラーメン", L"うどん", L"雑炊", L"一杯", L"デザート", L"スピーチ", L"乾杯", L"ご飯", L"ごはん",
                               L"パフェ", L"お茶漬け", L"アイス", L"そば", L"一品", L"おにぎり"})) {
                if (!at(L"締", 1) && Set(j, L"締", i, 1, L"shimeno")) return true;
            } else if (StartsAny(nx, {L"作業", L"担当", L"当番", L"シフト", L"バイト", L"準備", L"時間帯"}) && !has({L"月末", L"レジ", L"請求", L"経理", L"会計", L"伝票", L"売上"})) {
                if (!at(L"閉", 1) && Set(j, L"閉", i, 1, L"shimeno")) return true;
            }
        }
        // ---- 開く / 空く by a time
        if ((bits & 64) && rv.size() >= 3 && rv[0] == L'あ' && rv[1] == L'い' && (rv[2] == L'て' || rv[2] == L'た') && at(L"空", 1)) {
            view();
            const Chunk* ga = argWith({L"が"});
            const bool space = has({L"席", L"座席", L"予約", L"予定", L"部屋", L"枠", L"スケジュール", L"駐車場", L"空室", L"会議室", L"お腹", L"おなか", L"個室", L"日程", L"シフト"}) ||
                               (ga && (ClassOfEnd(ga->noun) & SP));
            bool from = false, only = false;
            for (const Chunk* c : args) {
                const uint32_t cl = ClassOfEnd(c->noun);
                if (part(c, {L"から", L"からは", L"まで"}) && ((cl & T) || EndsWith(c->noun, L"時") || EndsWith(c->noun, L"半"))) from = true;
                if (part(c, {L"しか", L"だけ"}) && ((cl & T) || EndsWith(c->noun, L"時"))) only = true;
                // (土曜も / 祝日も: what is open even then)
                if (part(c, {L"も", L"でも"}))
                    for (auto x : {L"曜", L"曜日", L"土日", L"祝日", L"休日", L"夜", L"夜間", L"深夜", L"早朝", L"年末年始", L"正月", L"お正月", L"お盆", L"連休", L"日祝", L"土日祝", L"定休日"})
                        if (EndsWith(c->noun, x)) only = true;
            }
            // (何時から空いていますか asks for a free hour unless the topic is a shop)
            if (from && a1 && EndsWith(a1->noun, L"何時")) {
                const Chunk* top = argWith({L"は", L"が"});
                if (!(top && ((ClassOfEnd(top->noun) & (F | L)) || nounIs(top, {L"ここ", L"そこ", L"あそこ", L"店", L"お店"})))) from = false;
            }
            if (!space && (from || only) && Set(j, L"開", i, 1, L"aku-time")) return true;
        }
        if ((bits & 64) && rv.size() >= 3 && rv[0] == L'あ' && std::wstring_view(L"かいくきけ").find(rv[1]) != std::wstring_view::npos && kana()) {
            view();
            if (a1 && a1 == args[0] && part(a1, {L"が"}) && nounIs(a1, {L"ドア", L"窓", L"鍵", L"蓋", L"ふた", L"扉", L"引き出し", L"瓶", L"袋", L"ファイル", L"ページ", L"シャッター", L"金庫", L"缶",
                                                                        L"戸", L"門", L"ロッカー", L"カギ", L"キャップ", L"ロック"}) &&
                CollocationTable::ConjOk(L'k', rv.substr(1), 1) && Set(j, L"開", i, 1, L"aku-kana")) return true;
        }
        // ---- 下りる / 降りる
        if ((bits & 128) && rv.size() >= 3 && rv[0] == L'お' && rv[1] == L'り' && (at(L"降", 1) || at(L"下", 1))) {
            view();
            if (at(L"降", 1) && a1 && part(a1, {L"まで", L"に", L"から", L"へ"}) && nounIs(a1, {L"人里", L"里", L"ふもと", L"麓", L"市街地", L"山"}) && Set(j, L"下", i, 1, L"oriru")) return true;
            if (at(L"下", 1) && a1 && part(a1, {L"を", L"から", L"で"}) && nounIs(a1, {L"電車", L"バス", L"車", L"タクシー", L"駅", L"飛行機", L"船", L"自転車", L"バイク", L"エレベーター", L"新幹線",
                                                                                       L"馬", L"停留所", L"バス停"}) && Set(j, L"降", i, 1, L"oriru")) return true;
        }
        if ((bits & 128) && rv.size() >= 3 && rv[0] == L'お' && rv[1] == L'り' && std::wstring_view(L"るまたて").find(rv[2]) != std::wstring_view::npos && kana()) {
            view();
            if (a1 && a1 == args[0] && part(a1, {L"で"}) && nounIs(a1, {L"駅", L"バス停", L"停留所", L"終点", L"次", L"隣の駅", L"手前"}) && Set(j, L"降", i, 1, L"oriru-kana")) return true;
        }
        // ---- 要る after a noun: 予約|入りますか is 予約は|要りますか
        if ((bits & 2) && rv.size() >= 4 && rv.substr(0, 2) == L"はい" && j == 0 && at(L"入", 2) && j == 0 && !L_.empty() &&
            StartsAny(rv, {L"はいりますか", L"はいりますで", L"はいらない", L"はいりません", L"はいらなか", L"はいりますよね"})) {
            view();
            if (a1 && a1 == args[0] && a1->kind == Chunk::BARE && !a1->comma && advs.empty() &&
                nounIs(a1, {L"予約", L"印鑑", L"はんこ", L"ハンコ", L"判子", L"袋", L"レジ袋", L"紙袋", L"箸", L"お箸", L"割り箸", L"切符", L"会費", L"許可", L"免許", L"資格", L"保証人", L"サイン", L"返事", L"手続き", L"書類",
                            L"パスポート", L"ビザ", L"身分証", L"身分証明書", L"お金", L"現金", L"充電器", L"傘", L"上着", L"砂糖", L"ミルク", L"領収書", L"レシート", L"ストロー", L"スプーン", L"フォーク", L"お釣り",
                            L"証明書", L"申込書", L"水着", L"タオル", L"弁当", L"お弁当", L"着替え", L"手袋", L"電池", L"説明", L"カバー", L"包装", L"おしぼり", L"ソース", L"わさび", L"氷", L"切手", L"保険証",
                            L"チケット", L"工具", L"説明書", L"暗証番号", L"パスワード", L"心配", L"遠慮", L"理由", L"お土産", L"手土産", L"お湯", L"薬"}) &&
                Set(j, L"は要", i, 2, L"wa-iru")) return true;
        }
        // ---- 呼んで: asked for when something happens (炊けたら|呼んで), nothing to read in the sentence
        if ((bits & 2048) && rv.substr(0, 3) == L"よんで" && at(L"読", 1)) {
            view();
            const std::wstring_view af = rv.size() > 3 ? rv.substr(3) : RC;
            const bool ask = af.empty() || StartsAny(af, {L"ね", L"くださ", L"下さ", L"くれ", L"ほし", L"欲し", L"もら", L"よ", L"いい", L"。", L"！"});
            const std::wstring c = pred ? pred->s : std::wstring();
            const bool cond = pred && (EndsWith(c, L"たら") || EndsWith(c, L"だら") || EndsWith(c, L"ら") || EndsWith(c, L"れば") || EndsWith(c, L"ときは") || EndsWith(c, L"とき") || EndsWith(c, L"時は") ||
                                       EndsWith(c, L"なら"));
            bool object = false;
            for (const Chunk* x : args) if (part(x, {L"を", L"は", L"も", L"が"}) || x->kind == Chunk::BARE) object = true;
            const uint32_t anyM = [&]() { uint32_t m = 0; for (const Chunk& x : cs) if (x.kind == Chunk::ARG || x.kind == Chunk::BARE || x.kind == Chunk::GEN) m |= ClassOfEnd(x.noun) & M; return m; }();
            if (ask && cond && !object && !anyM &&
                !HasAny(L_, {L"時間", L"暇", L"興味", L"よかったら", L"良かったら", L"よければ", L"余裕", L"気が向", L"届い", L"書け", L"書い", L"書き", L"更新", L"公開", L"送", L"発売", L"本", L"手紙", L"メール", L"小説",
                             L"漫画", L"マンガ", L"新聞", L"雑誌", L"資料", L"記事", L"説明", L"絵本", L"字", L"文", L"眠れ", L"寝る"}) &&
                Set(j, L"呼", i, 1, L"yonde")) return true;
        }
        // ---- 吐く: 履く and 掃く take an object, 吐く stands alone
        if ((bits & 512) && rv.size() >= 3 && rv.substr(0, 2) == L"はい" && (rv[2] == L'た' || rv[2] == L'て') && (at(L"履", 1) || at(L"掃", 1))) {
            view();
            bool object = false, sick = false, wear = false;
            for (const Chunk* x : args) if (x->kind != Chunk::QTY && (part(x, {L"を", L"も"}) || x->kind == Chunk::BARE || (part(x, {L"は", L"が"}) && !(ClassOfEnd(x->noun) & (P | A | T))))) object = true;
            for (const Chunk& x : cs) if (ClassOfEnd(x.noun) & C) wear = true;
            size_t e = 0;
            while (e < RC.size() && IsNounCh(RC[e])) ++e;
            if (e > 0 && AttrForm(rv)) object = true; // (昨日|履いた|靴)
            for (const Chunk* x : args) {
                if (x->kind == Chunk::QTY && HasAny(x->s, {L"回", L"度"})) sick = true;
                if (part(x, {L"が"}) && (ClassOfEnd(x->noun) & (P | A))) sick = true;
                if (part(x, {L"で"}) && nounIs(x, {L"車", L"車内", L"車の中", L"トイレ", L"教室", L"学校", L"電車", L"バス", L"保育園", L"幼稚園", L"布団", L"飛行機", L"船", L"駅"})) sick = true;
            }
            if (adv({L"回も", L"何度も", L"何回も", L"急に", L"突然"})) sick = true;
            const std::wstring_view af = rv[2] == L'て' ? (rv.size() > 3 ? rv.substr(3) : RC) : std::wstring_view();
            if (StartsAny(af, {L"み", L"行", L"いく", L"いっ", L"くださ", L"き", L"出", L"歩"})) sick = false; // (履いてみる, 履いていく)
            if (sick && !object && !wear && !has({L"靴", L"靴下", L"ズボン", L"スカート", L"パンツ", L"ブーツ", L"サンダル", L"スリッパ", L"サイズ", L"床", L"庭", L"玄関", L"ほうき", L"掃除"}) &&
                Set(j, L"吐", i, 1, L"haku-alone")) return true;
        }
        // ---- は|知らない, は|混んで: the topic's は read as a part of the verb
        if ((bits & 2) && StartsAny(rv, {L"はしらな", L"はしらされな", L"はしらされませ", L"はしらされず", L"はしらされてな", L"はしらされていな", L"はしらされていませ", L"はしらず", L"はしりませ"}) && at(L"走", 2)) {
            LT = L_ + t.substr(0, j);
            const wchar_t b = LT.size() >= 2 ? LT[LT.size() - 2] : 0;
            bool know = EndsWith(LT, L"と") && b && std::wstring_view(L"るただいうくすつぬむぶ").find(b) != std::wstring_view::npos && !EndsWith(LT, L"ぼくと") && !EndsWith(LT, L"あなたと");
            if (!know && StartsAny(rv, {L"はしらされ"}) && EndsWith(LT, L"に")) know = true;
            if (know && Set(j, L"は知", i, 2, L"wa-shiru")) return true;
        }
        if ((bits & 2) && StartsAny(rv, {L"はこんでいる", L"はこんでいた", L"はこんでいて", L"はこんでいな", L"はこんでいま", L"はこんでる", L"はこんでた", L"はこんでて", L"はこんでな"}) &&
            !StartsAny(rv, {L"はこんでいただ"}) && at(L"運", 2)) {
            view();
            if (a1 && a1 == args[0] && a1->kind == Chunk::BARE && !a1->comma && advs.empty() && !argWith({L"を"}) && (RV.empty() || RV[0] == L'、' || !IsNounCh(RC[0])) &&
                ((ClassOfEnd(a1->noun) & (L | F | T)) || nounIs(a1, {L"道", L"道路", L"電車", L"バス", L"車内", L"店内", L"高速", L"高速道路", L"レジ", L"窓口", L"夜", L"朝", L"夕方", L"昼", L"週末", L"土日", L"平日",
                                                                    L"駅前", L"帰り", L"行き"})) &&
                Set(j, L"は混", i, 2, L"wa-komu")) return true;
        }
        // ---- 初めて / 始めて
        // 初めて|の (引っ越してから初めての冬); after a て-form what one does for the first time follows (結婚してから初めてけんかした, 話を聞いて初めて知った),
        // unless はじめて itself goes on as a verb (準備してから|始めて|いる)
        if ((bits & 2) && StartsAny(rv, {L"はじめて"}) && at(L"始", 2)) {
            const std::wstring_view f = rv.substr(4);
            if (f == L"の" && Set(j, L"初", i, 2, L"hajimete-no")) return true;
            view();
            LT = L_ + t.substr(0, j);
            const auto teForm = [&](const std::wstring& s) { return EndsWith(s, L"て") || EndsWith(s, L"んで") || EndsWith(s, L"いで"); };
            const bool after = teForm(LT) || (EndsWith(LT, L"から") && teForm(LT.substr(0, LT.size() - 2)));
            if (f.empty() && after && !RV.empty() && RV[0] != L'、' && !(IsNumCh(RC[0]) || RC[0] == L'数' || RC[0] == L'何' || RC[0] == L'半') &&
                !StartsAny(RV, {L"いる", L"いた", L"いて", L"いな", L"いま", L"くだ", L"みる", L"みた", L"みて", L"みよ", L"みま", L"おく", L"おい", L"おき", L"おこう", L"もい", L"もよ", L"もだ", L"ほし", L"くれ", L"しま", L"はい", L"はだ", L"から"}) &&
                Set(j, L"初", i, 2, L"te-hajimete")) return true;
        }
        if ((bits & 2) && rv == L"はじめて" && (at(L"始", 2) || at(L"初", 2))) {
            const bool start = at(L"始", 2);
            if (!start) at(L"初", 2);
            view();
            size_t q = 0;
            while (q < RC.size() && (IsNumCh(RC[q]) || RC[q] == L'数' || RC[q] == L'何' || RC[q] == L'半')) ++q;
            const bool span = (q > 0 && q < RC.size() && std::wstring_view(L"年月日週時分かヶヵカ箇").find(RC[q]) != std::wstring_view::npos) ||
                              (StartsAny(RC, {L"から", L"まもな", L"間もな", L"しばらく"}) && !StartsAny(RC, {L"からだ"}));
            const bool obj = argWith({L"を"}) != nullptr;
            if (!start && obj && a1 && a1->part == L"を" && span && Set(j, L"始", i, 2, L"hajimete")) return true;
            const bool ends = RC.empty() || RV[0] == L'、' ||
                              StartsAny(RC, {L"み", L"見", L"い", L"くだ", L"下さ", L"く", L"し", L"お", L"も", L"よ", L"ね", L"か", L"ほ", L"欲", L"。", L"！", L"？", L"は", L"て", L"ま", L"置"});
            if (start && !obj && !span && !ends && !te && advs.empty() && a1 && a1 == args[0] && part(a1, {L"に", L"へ", L"で"}) && !(ClassOfEnd(a1->noun) & (T | D | E)) &&
                Set(j, L"初", i, 2, L"hajimete")) return true;
        }
        // 京都に|初めて行った, 海を|初めて見た (one clause)
        if ((bits & 2) && rv.size() > 5 && rv.substr(0, 4) == L"はじめて" && at(L"始", 2) && t.size() > j + 4) {
            view();
            const std::wstring_view f = rv.substr(4), tf = std::wstring_view(t).substr(j + 3);
            const bool go = f[0] == L'い' && tf[0] == L'い' && std::wstring_view(L"っくき").find(f[1]) != std::wstring_view::npos && !StartsAny(f, {L"いくつ"}) && a1 && a1 == args[0] &&
                            part(a1, {L"に", L"へ"}) && PlaceNoun(a1->noun);
            const bool see = f[0] == L'み' && tf[0] == L'み' && std::wstring_view(L"たるて").find(f[1]) != std::wstring_view::npos && a1 && a1 == args[0] && a1->part == L"を" &&
                             nounIs(a1, {L"海", L"雪", L"富士山", L"オーロラ", L"流れ星", L"ホタル", L"蛍", L"虹", L"雲海", L"本物", L"実物", L"景色", L"光景", L"夜景", L"流氷", L"歌舞伎", L"パンダ"});
            if (go || see) {
                *out = t.substr(0, j) + L"初めて" + (go ? L"行" : L"見") + t.substr(j + 4);
                why = L"hajimete-iku";
                return true;
            }
        }
        // ---- 〜って|書いてある
        if ((bits & 8192) && rv.substr(0, 3) == L"かいて" && at(L"描", 1)) {
            LT = L_ + t.substr(0, j);
            if (StartsAny(rv.size() > 3 ? rv.substr(3) : RV, {L"ある", L"あっ", L"あり", L"あれ", L"な"}) && (EndsWith(LT, L"って") || EndsWith(LT, L"と") || EndsWith(LT, L"とか")) &&
                Set(j, L"書", i, 1, L"kaite-aru")) return true;
        }
        // ---- 要介護二|になった (担う takes を)
        if ((bits & 2) && rv.substr(0, 3) == L"になっ" && at(L"担", 2)) {
            view();
            if (a1 && a1 == args[0] && a1->kind == Chunk::BARE && !argWith({L"を"}) && Set(j, rv.substr(0, 2), i, 2, L"ninatta")) return true;
        }
        // ---- を|突かれる (疲れる takes no object), を|巻ける
        if ((bits & 32768) && rv.substr(0, 3) == L"つかれ" && at(L"疲", 2)) {
            view();
            if (a1 && a1 == args[0] && a1->part == L"を" && nounIs(a1, {L"隙", L"すき", L"弱点", L"急所", L"核心", L"意表", L"不意", L"盲点", L"背後", L"痛いところ", L"虚", L"裏"}) && Set(j, L"突か", i, 2, L"tsukareru")) return true;
        }
        // きゅうりが|漬かった (使う takes no such subject)
        if ((bits & 32768) && rv.size() >= 3 && rv.substr(0, 2) == L"つか" && std::wstring_view(L"るっりら").find(rv[2]) != std::wstring_view::npos && at(L"使", 2)) {
            view();
            const Chunk* ga = argWith({L"が"});
            if (ga && !argWith({L"を"}) && nounIs(ga, {L"きゅうり", L"キュウリ", L"胡瓜", L"なす", L"ナス", L"茄子", L"大根", L"白菜", L"かぶ", L"カブ", L"梅", L"梅干し", L"キムチ", L"漬物", L"漬け物", L"ぬか漬け",
                                                       L"浅漬け", L"らっきょう", L"野菜"}) &&
                Set(j, L"漬か", i, 2, L"tsukaru")) return true;
        }
        if ((bits & 32768) && rv.size() >= 3 && rv[0] == L'ま' && rv[1] == L'け' && at(L"負", 1)) {
            view();
            const Chunk* obj = argWith({L"を"});
            if (obj && nounIs(obj, {L"卵焼き", L"だし巻き卵", L"卵", L"海苔", L"のり", L"寿司", L"髪", L"包帯", L"マフラー", L"ネジ", L"ねじ", L"糸", L"テープ", L"生地", L"春巻き", L"タオル"}) && Set(j, L"巻", i, 1, L"makeru")) return true;
        }
        // ---- 図る takes an object: without one it is 測る
        if ((bits & 2) && rv.size() >= 3 && rv.substr(0, 2) == L"はか" && std::wstring_view(L"るっりらろ").find(rv[2]) != std::wstring_view::npos && at(L"図", 2)) {
            view();
            if (!argWith({L"を", L"は", L"も", L"が", L"に"}) && (args.empty() || args[0]->kind != Chunk::BARE) && !StartsAny(RC, {L"よう"}) && Set(j, L"測", i, 2, L"hakaru")) return true;
        }
        // ---- 合わない|大きさ
        if ((bits & 32768) && rv.size() >= 2 && rv[0] == L'あ' && (rv[1] == L'わ' || rv[1] == L'う' || rv[1] == L'っ') && at(L"会", 1) && AttrForm(rv) &&
            StartsAny(RC, {L"大きさ", L"サイズ", L"色", L"形", L"味", L"長さ", L"高さ", L"靴", L"服", L"眼鏡", L"メガネ", L"枕", L"ブーツ", L"部品", L"ネジ", L"ねじ", L"電池", L"薬"})) {
            view();
            size_t e = 0;
            while (e < RC.size() && IsNounCh(RC[e])) ++e;
            const std::wstring n(RC.substr(0, e));
            bool thing = RC.substr(0, 3) == L"大きさ";
            for (auto x : {L"サイズ", L"色", L"形", L"味", L"長", L"高", L"靴", L"服", L"眼鏡", L"メガネ", L"枕", L"ブーツ", L"部品", L"ネジ", L"電池", L"薬"}) if (n == x) thing = true;
            const bool fits = a1 && a1 == args[0] ? part(a1, {L"に", L"には", L"が", L"と"}) && !(ClassOfEnd(a1->noun) & (P | T | D)) : args.empty() && rv[1] == L'わ';
            if (thing && fits && Set(j, L"合", i, 1, L"au-size")) return true;
        }
        // ---- 話していた|本 (離す takes を)
        if ((bits & 2) && rv.substr(0, 3) == L"はなし" && rv.size() >= 4 && at(L"離", 2)) {
            view();
            const Chunk* to = argWith({L"と", L"に", L"とは", L"には"});
            bool when = false;
            for (const Chunk& c : cs) if (c.kind == Chunk::ADVB || c.kind == Chunk::BARE) if (HasAny(c.s, {L"この間", L"このあいだ", L"昨日", L"さっき", L"以前", L"この前", L"先日", L"先週"})) when = true;
            if (!argWith({L"を"}) && !has({L"手", L"目", L"距離", L"間隔", L"席", L"机"}) &&
                (when || (to && (ClassOfEnd(to->noun) & P)) || StartsAny(RC, {L"こと", L"件", L"内容", L"通り", L"とおり"})) && Set(j, L"話", i, 2, L"hanasu")) return true;
        }
        if ((bits & 2) && rv.size() >= 3 && rv.substr(0, 2) == L"はな" && std::wstring_view(L"さしすせそ").find(rv[2]) != std::wstring_view::npos && at(L"話", 2)) {
            view();
            if (a1 && a1 == args[0] && a1->part == L"を" &&
                nounIs(a1, {L"手", L"目", L"視線", L"おもちゃ", L"マイク", L"ハンドル", L"スマホ", L"携帯", L"距離", L"間隔", L"受話器", L"リード", L"ロープ", L"肌身", L"机と机の間"}) &&
                Set(j, L"離", i, 2, L"hanasu-te")) return true;
        }
        // ---- 振る (降る is said of the weather)
        if ((bits & 256) && rv.size() >= 2 && rv[0] == L'ふ' && std::wstring_view(L"るっりられろ").find(rv[1]) != std::wstring_view::npos && at(L"降", 1)) {
            view();
            const Chunk* obj = argWith({L"を"});
            const bool sky = has({L"雨", L"大雨", L"小雨", L"雪", L"大雪", L"初雪", L"雹", L"ひょう", L"みぞれ", L"灰", L"火山灰", L"天気", L"傘", L"予報", L"梅雨", L"台風", L"夕立", L"雷", L"霜", L"災難", L"外", L"星", L"空", L"雲", L"風", L"午後から", L"夜から"}) || HasAny(R_, {L"積も", L"濡れ", L"やむ", L"止む"}) ||
                             HasAny(L_, {L"曇", L"くもっ", L"晴れ", L"冷え", L"寒", L"続けて", L"続いて", L"かけて"});
            // 脇を|締めて|振る: how the bat is held
            const bool hold = te && cs.size() >= 2 && cs.back().kind == Chunk::PRED && cs[cs.size() - 2].kind == Chunk::ARG && cs[cs.size() - 2].part == L"を";
            if (!sky && ((obj && nounIs(obj, {L"手", L"首", L"バット", L"ラケット", L"尻尾", L"しっぽ", L"塩", L"旗", L"腰", L"サイコロ", L"クラブ", L"竿", L"腕", L"頭", L"鈴", L"ペンライト", L"瓶", L"缶", L"容器"})) || (hold && !argWith({L"が"}))) &&
                Set(j, L"振", i, 1, L"furu")) return true;
        }
        // 風が吹いて|降り出した: nothing is swung
        if ((bits & 256) && StartsAny(rv, {L"ふりだした", L"ふりだして", L"ふりだす", L"ふりそう", L"ふりはじ", L"ふりつづ", L"ふってき"}) && at(L"振", 1)) {
            view();
            if (!argWith({L"を"}) && !has({L"話", L"話題", L"手", L"首", L"腰", L"尻尾", L"しっぽ", L"バット", L"仕事", L"小切手", L"質問", L"賽", L"サイコロ"}) && Set(j, L"降", i, 1, L"furi-dasu")) return true;
        }
        // ---- 〜の|表れ, 悲しみが|癒える
        if ((bits & 32768) && rv.substr(0, 4) == L"あらわれ" && at(L"現", 3)) {
            LT = L_ + t.substr(0, j);
            if (EndsWith(LT, L"の") && (rv.size() == 4 || StartsAny(rv.substr(4), {L"だ", L"で", L"と", L"な"})) && Set(j, L"表", i, 3, L"araware")) return true;
        }
        if ((bits & 2) && rv.size() >= 3 && rv[0] == L'い' && rv[1] == L'え' && std::wstring_view(L"なるたてまず").find(rv[2]) != std::wstring_view::npos && at(L"言", 1)) {
            view();
            bool hurt = false;
            for (const Chunk* c : args) if (part(c, {L"が", L"は", L"も"}) && nounIs(c, {L"悲しみ", L"傷", L"痛み", L"疲れ", L"病", L"寂しさ", L"苦しみ"})) hurt = true;
            bool told = argWith({L"を", L"と"}) != nullptr;
            for (const Chunk* c : args) if (part(c, {L"に", L"には", L"にも", L"で", L"では", L"でも"}) && !nounIs(c, {L"簡単", L"すぐ", L"完全", L"時間", L"薬", L"温泉", L"一生", L"そう簡単"})) told = true;
            if (hurt && !told && Set(j, L"癒", i, 1, L"ieru")) return true;
        }
        // ---- 酔った|友人
        if ((bits & 32768) && rv == L"よった" && at(L"寄", 1)) {
            view();
            size_t e = 0;
            while (e < RC.size() && IsNounCh(RC[e])) ++e;
            if (!argWith({L"に", L"へ", L"も", L"は"}) && e > 0 && !(e < RC.size() && RC[e] == L'の') && (ClassOfEnd(std::wstring(RC.substr(0, e))) & P) && Set(j, L"酔", i, 1, L"yotta")) return true;
        }
        // ---- 泊まってみたい: only a person wants to
        if ((bits & 16384) && at(L"止", 1) && (StartsAny(rv, {L"とまってみたい", L"とまってみたく", L"とまってみたか", L"とまりたい", L"とまりたく", L"とまりたか", L"とまってみよう"}) ||
                               (rv == L"とまって" && StartsAny(RV, {L"みたい", L"みたく", L"みたか", L"みよう"})) || (rv == L"とまってみ" && StartsAny(RV, {L"たい", L"たく", L"たか", L"よう"})))) {
            view();
            if (!argWith({L"が"}) && !has({L"信号", L"電車", L"車", L"バス", L"時間", L"時計"}) && Set(j, L"泊", i, 1, L"tomaru-want")) return true;
        }
        // ---- 〜ほうが|勝ちだ, 当たりが|きつい
        if ((bits & 1024) && rv.substr(0, 2) == L"かち" && at(L"価値", 2)) {
            LT = L_ + t.substr(0, j);
            const bool cop = StartsAny(rv.size() > 2 ? rv.substr(2) : RV, {L"だ", L"です", L"でし", L"じゃ", L"。", L"！"}) || (rv.size() == 2 && RV.empty());
            const bool side = EndsWith(LT, L"ほうが") || EndsWith(LT, L"方が") || EndsWith(LT, L"もの") || EndsWith(LT, L"組の") || EndsWith(LT, L"チームの");
            if (cop && side && !has({L"値段", L"歴史", L"宝石", L"美術品", L"お金", L"土地"}) && Set(j, L"勝ち", i, 2, L"kachi")) return true;
        }
        if ((bits & 2) && rv.substr(0, 3) == L"あたり" && at(L"辺", 2)) {
            LT = L_ + t.substr(0, j);
            const std::wstring_view af = rv.substr(3);
            view();
            // (部長は|当たりがきつい, 新人への|当たりが強い; この辺り, 膝の辺り stay)
            const bool who = LT.empty() || EndsWith(LT, L"は") || EndsWith(LT, L"が") || EndsWith(LT, L"への") || EndsWith(LT, L"での") || EndsWith(LT, L"、") ||
                             (!cs.empty() && cs.back().kind == Chunk::GEN && (ClassOfEnd(cs.back().noun) & P));
            if (((af == L"が" || af == L"も" || af == L"は") && who && StartsAny(RV, {L"きつい", L"きつく", L"きつか", L"強", L"弱", L"柔ら", L"やわら", L"悪", L"ひど"})) || EndsWith(LT, L"一番の"))
                if (Set(j, L"当た", i, 2, L"atari")) return true;
        }
        // ---- 速さ: how fast something is (早さ of what comes early)
        if ((bits & 4096) && rv.substr(0, 3) == L"はやさ" && at(L"早", 2)) {
            view();
            if (!has({L"朝", L"対応", L"返信", L"返事", L"到着", L"時期", L"手", L"配達", L"納品", L"上達", L"帰り", L"起床", L"出発"}) && !HasAny(LT, {L"起きる", L"寝る", L"来る", L"終わる", L"決まる"}) &&
                Set(j, L"速", i, 2, L"hayasa")) return true;
        }
        // ---- 撮る at a sight, no object (公園で|撮りました)
        if ((bits & 16) && rv.size() >= 3 && (StartsAny(rv, {L"とった", L"とりまし", L"とってき"})) && at(L"取", 1)) {
            view();
            bool object = false;
            for (const Chunk* x : args) if (part(x, {L"を", L"が", L"は", L"も"}) || x->kind == Chunk::BARE || x->kind == Chunk::QTY) object = true;
            if (!object && a1 && a1 == args[0] && part(a1, {L"で"}) &&
                nounIs(a1, {L"嵐山", L"富士山", L"展望台", L"湖", L"滝", L"神社", L"お寺", L"海岸", L"高原", L"牧場", L"動物園", L"水族館", L"京都", L"沖縄", L"北海道", L"旅先", L"旅行先", L"桜並木", L"遊園地", L"橋の上", L"山頂", L"公園"}) &&
                (RC.empty() || !IsNounCh(RC[0]) || StartsAny(RC, {L"写真", L"一枚"})) && Set(j, L"撮", i, 1, L"toru-place")) return true;
        }
        if ((bits & 32768) && rv == L"よって" && at(L"酔", 1) && EndsWith(L_ + t.substr(0, j), L"に") &&
            StartsAny(RC, {L"違", L"ちが", L"変わ", L"かわ", L"異な", L"様々", L"さまざま", L"まちまち", L"決ま", L"左右"}) &&
            !(StartsAny(RC, {L"違う", L"ちがう", L"異なる"}) && RC.size() > 3 && (IsNounCh(RC[2]) || (IsNounCh(RC[3]) && RC[2] != L'の')) && !StartsAny(RC, {L"違う味", L"違う香り", L"違う値段", L"違う飲み方", L"ちがう味", L"異なる味"})) &&
            Set(j, L"よ", i, 1, L"niyotte")) return true;
        // ---- お酒に|酔って (not によって)
        if ((bits & 32768) && rv == L"よって" && j == 0 && kana()) {
            view();
            if (a1 && a1 == args[0] && part(a1, {L"に"}) &&
                nounIs(a1, {L"酒", L"お酒", L"ワイン", L"ビール", L"日本酒", L"焼酎", L"ウイスキー", L"船", L"車", L"バス", L"雰囲気", L"人混み", L"乗り物", L"タクシー", L"フェリー"}) &&
                StartsAny(RC, {L"寝", L"しま", L"いる", L"いた", L"いて", L"います", L"倒", L"暴", L"帰", L"転", L"気持ち", L"気分", L"吐", L"ふら", L"絡", L"記憶", L"迷惑", L"潰", L"つぶ", L"歩", L"顔"}) &&
                Set(j, L"酔", i, 1, L"yotte")) return true;
        }
        // ---- 重い / 思い
        if ((bits & 4096) && rv.substr(0, 3) == L"おもい" && at(L"思", 2)) {
            view();
            const std::wstring_view af = rv.substr(3);
            const bool adjTail = af.empty() ? (RV.empty() || StartsAny(RV, {L"から", L"ので", L"けど", L"です", L"し", L"よ", L"ね"})) :
                                 StartsAny(af, {L"から", L"ので", L"けど", L"です", L"よ", L"ね", L"んで", L"わ", L"かな"});
            const bool nounBefore = !cs.empty() && (cs.back().kind == Chunk::GEN || cs.back().kind == Chunk::ATTR || EndsWith(LT, L"という") || EndsWith(LT, L"との"));
            const bool subj = a1 && a1 == args[0] && part(a1, {L"が", L"は", L"も"}) && !(ClassOfEnd(a1->noun) & P);
            if (adjTail && !nounBefore && (LT.empty() || subj || te) && Set(j, L"重", i, 2, L"omoi")) return true;
        }
        // ---- 速い / 早い
        if ((bits & 4096) && rv.size() >= 3 && rv[0] == L'は' && rv[1] == L'や' && at(L"早", 2)) {
            view();
            const std::wstring_view af = rv.substr(2);
            const bool ku = af == L"く";
            static const Words speed = ParseEvidence(
                L"がを:足 球 ボール 車 電車 新幹線 船 流れ 川の流れ 水の流れ スピード 速度 回転 頭の回転 処理 処理速度 動作 通信 通信速度 回線 ネット ネットワーク Wi-Fi ダウンロード 読み込み "
                L"テンポ リズム ペース 呼吸 脈 脈拍 心拍 心拍数 鼓動 シャッタースピード 風 波 光 津波 エレベーター 自転車 パソコン 馬 反応速度 打球 歩き方 話し方 しゃべり方 口調 動き 走り 足取り "
                L"スイング 起動 走るの 泳ぐの 歩くの 話すの しゃべるの 動くの 回るの 流れるの 飛ぶの 打つの 走り方 計算 飲み込み "
                L"再生速度 表示速度 印刷 インターネット 音 タイピング|を:本");
            bool fast = false;
            if (a1 && a1 == args[0] && !te && advs.empty()) {
                const bool subj = part(a1, {L"が", L"は", L"も", L"の", L"のが"}) || a1->kind == Chunk::BARE;
                // (足が早い of food: it goes bad soon)
                const bool food = nounIs(a1, {L"足"}) && has({L"刺身", L"魚", L"食材", L"生もの", L"野菜", L"豆腐", L"当日", L"日持ち", L"消費期限", L"冷蔵", L"食べ物", L"サバ", L"鯖", L"牡蠣", L"貝"});
                if (subj && !ku && !food && NounMatch(speed, a1->noun, GA)) fast = true;
                if (a1->part == L"を" && ku && StartsAny(RV, {L"する", L"し", L"すれ", L"でき", L"出来"}) && NounMatch(speed, a1->noun, WO)) fast = true;
                if (a1->part == L"が" && ku && StartsAny(RV, {L"なる", L"なっ", L"なり", L"感じ", L"ない"}) && NounMatch(speed, a1->noun, GA)) fast = true;
                // 話が速くて聞き取れない (話が早い is another matter)
                if (subj && !ku && nounIs(a1, {L"話", L"英語", L"説明", L"授業", L"歌", L"曲"}) && HasAny(R_, {L"聞き取", L"ついて", L"追いつ", L"メモ", L"わから", L"分から", L"理解"})) fast = true;
            }
            if (ku && !fast && StartsAny(RV, {L"走", L"泳", L"回る", L"回っ", L"回り", L"回し", L"回す", L"回転", L"投げ", L"滑", L"しゃべ", L"漕", L"読む", L"読め", L"読み", L"歩"})) {
                if (!StartsAny(RV, {L"読み"}) || HasAny(R_, {L"コツ", L"方法"})) fast = StartsAny(RV, {L"読"}) ? HasAny(R_, {L"コツ", L"こつ", L"方法", L"練習", L"力", L"には"}) : true;
            }
            if (fast && Set(j, L"速", i, 2, L"hayai")) return true;
        }
        // ---- 写る in a photograph (vsense129 has 映る for a screen)
        if ((bits & 16) && rv.size() >= 3 && rv[0] == L'う' && rv[1] == L'つ' && std::wstring_view(L"るりっら").find(rv[2]) != std::wstring_view::npos && at(L"映", 2)) {
            view();
            if (has({L"写真", L"カメラ", L"シャッター", L"シャッタースピード", L"レンズ", L"フラッシュ", L"集合写真", L"一眼レフ", L"デジカメ", L"アルバム", L"レントゲン", L"心霊写真", L"プリント"}) &&
                !has({L"画面", L"テレビ", L"モニター", L"鏡", L"水面", L"プロジェクター", L"スクリーン", L"ディスプレイ", L"動画", L"防犯カメラ", L"ウェブカメラ", L"監視カメラ", L"映像", L"液晶", L"ビデオ", L"窓", L"瞳", L"目"}) &&
                Set(j, L"写", i, 2, L"utsuru-photo")) return true;
        }
        // ---- 絵を掛ける, むく
        if ((bits & 8192) && rv.size() >= 3 && rv[0] == L'か' && rv[1] == L'け' && (at(L"描", 1) || at(L"書", 1))) {
            view();
            const Chunk* ni = argWith({L"に", L"には", L"へ"});
            if (a1 && a1->part == L"を" && nounIs(a1, {L"絵", L"写真", L"カレンダー", L"額", L"時計", L"タオル", L"コート", L"帽子", L"鏡", L"ポスター", L"服", L"上着"}) && ni &&
                nounIs(ni, {L"壁", L"廊下", L"玄関", L"部屋", L"リビング", L"ハンガー", L"フック", L"椅子", L"居間", L"寝室"}) && Set(j, L"掛", i, 1, L"kakeru")) return true;
        }
        if ((bits & 8192) && rv.size() >= 2 && rv[0] == L'む' && at(L"向", 1) && std::wstring_view(L"くいきかけこ").find(rv[1]) != std::wstring_view::npos) {
            view();
            static const Words peel = ParseEvidence(
                L"を:皮 りんご リンゴ みかん ミカン 殻 卵 ゆで卵 茹で卵 玉ねぎ 玉葱 じゃがいも にんじん 人参 柿 桃 梨 バナナ 枝豆 えび エビ 海老 栗 トマト キウイ 大根 ごぼう 野菜 果物 薄皮 甘皮 "
                L"ニンニク にんにく 里芋 さつまいも ぶどう オレンジ グレープフルーツ 牙 芋 渋皮 フルーツ マンゴー アボカド");
            bool pe = false;
            const wchar_t f2 = rv.size() > 2 ? rv[2] : 0;
            const bool form = rv[1] == L'く' || rv[1] == L'い' || (rv[1] == L'き' && f2 && std::wstring_view(L"まなたおや").find(f2) != std::wstring_view::npos) ||
                              (rv[1] == L'け' && f2 && std::wstring_view(L"るたなまば").find(f2) != std::wstring_view::npos) ||
                              (rv[1] == L'か' && f2 && std::wstring_view(L"なれせず").find(f2) != std::wstring_view::npos) || rv == L"むこう";
            for (const Chunk* c : args) if (form && (part(c, {L"を", L"は", L"も", L"が"}) || c->kind == Chunk::BARE) && NounMatch(peel, c->noun, WO) &&
                                            (rv != L"むこう" || c->part == L"を")) pe = true;
            if (!pe && form && rv != L"むこう" && !argWith({L"を", L"に"})) {
                for (const Chunk& c : cs) if ((c.kind == Chunk::ARG || c.kind == Chunk::BARE) && part(&c, {L"は", L"を", L"も", L"が", L""}) && NounMatch(peel, c.noun, WO)) pe = true;
                if (!pe && has({L"ピーラー", L"皮", L"殻"})) pe = true;
            }
            if (pe && Set(j, rv.substr(0, 1), i, 1, L"muku")) return true;
        }
        // ---- 建てる without a building
        if ((bits & 16384) && rv.size() >= 2 && rv[0] == L'た' && at(L"建", 1)) {
            if (!has({L"家", L"一軒家", L"一戸建て", L"戸建て", L"ビル", L"マンション", L"アパート", L"小屋", L"倉庫", L"工場", L"城", L"お城", L"塔", L"寺", L"お寺", L"神社", L"教会", L"墓", L"お墓", L"銅像",
                      L"像", L"石碑", L"碑", L"記念碑", L"学校", L"校舎", L"病院", L"ホテル", L"施設", L"別荘", L"新居", L"マイホーム", L"自宅", L"住宅", L"タワー", L"店舗", L"店", L"会館", L"庁舎",
                      L"物置", L"ログハウス", L"実家", L"土地", L"一階", L"二階", L"建物", L"大工", L"宮殿", L"堂", L"館", L"ドーム", L"スタジアム", L"物件", L"ハウス", L"会社", L"ピラミッド",
                      L"図書館", L"体育館", L"美術館", L"博物館", L"公民館", L"保育園", L"幼稚園", L"離れ", L"ガレージ", L"車庫", L"平屋", L"鉄筋", L"木造", L"築", L"仮設", L"駅ビル", L"団地", L"寮",
                      L"事務所", L"研究所", L"発電所", L"寺院", L"金閣寺", L"部屋"}) &&
                !HasAny(L_ + R_ + t, {L"館", L"塔", L"城", L"寺", L"院", L"舎", L"楼", L"碑", L"像", L"宅", L"殿", L"堂", L"棟", L"屋", L"社", L"園", L"校", L"荘", L"所", L"場", L"店", L"橋", L"庫",
                                      L"門", L"庵", L"蔵", L"ハウス", L"住"}) &&
                Set(j, L"立", i, 1, L"tateru")) return true;
        }
        // ---- 診る
        if ((bits & 32768) && rv.substr(0, 2) == L"みて" && at(L"見", 1)) {
            const std::wstring_view af = rv.size() > 2 ? rv.substr(2) : RV;
            if (StartsAny(af, {L"もら", L"貰", L"くれ", L"いただ", L"頂", L"ほし"})) {
                view();
                const Chunk* obj = argWith({L"を"});
                const bool medical = has({L"整形外科", L"歯科", L"産婦人科", L"婦人科", L"精神科", L"心療内科", L"初診", L"保険証", L"高熱", L"発熱", L"症状", L"専門医", L"名医", L"夜間救急", L"当番医",
                                          L"休日診療", L"町医者", L"病院", L"医者", L"お医者さん", L"内科", L"外科", L"皮膚科", L"眼科", L"耳鼻科", L"小児科", L"獣医", L"獣医さん", L"動物病院", L"専門の先生", L"医師", L"ドクター", L"主治医", L"かかりつけ", L"救急外来", L"整骨院", L"接骨院", L"熱が下がら"}) ||
                                     (HasAny(L_, {L"予約なし", L"予約が", L"予約は", L"予約しなくても"}) && !has({L"車", L"ディーラー", L"占い", L"手相", L"修理", L"見積", L"見積もり"}));
                bool ill = has({L"急病", L"急患", L"高熱", L"けが", L"怪我", L"ケガ", L"具合", L"体調", L"発疹", L"湿疹", L"往診"});
                for (const Chunk& c : cs) if ((c.kind == Chunk::ARG || c.kind == Chunk::BARE || c.kind == Chunk::GEN) && (ClassOfEnd(c.noun) & I) && !(ClassOfEnd(c.noun) & P)) ill = true;
                if (HasAny(L_, {L"食べなく", L"元気がな", L"吐い", L"下痢", L"ぐったり", L"食欲", L"血が", L"腫れ", L"しびれ", L"鼻水"})) ill = true;
                if (ill && has({L"手相", L"占い", L"宿題", L"作文", L"原稿", L"車", L"パソコン", L"フォーム", L"姿勢", L"動き", L"ディーラー", L"修理", L"美容院", L"美容師"})) ill = false;
                if ((medical || ill) && !(obj && !(ClassOfEnd(obj->noun) & (P | A | I))) && Set(j, L"診", i, 1, L"miru")) return true;
            }
        }
        // ---- 会う / 合う
        if ((bits & 32768) && rv.size() >= 3 && rv[0] == L'あ' && rv[1] == L'っ' && (rv[2] == L'た' || rv[2] == L'て') && (kana() || at(L"合", 1))) {
            view();
            const Chunk* ga = argWith({L"が", L"は", L"も"});
            const bool gaThing = ga && ga->part == L"が" && !Told(ga->noun);
            const Chunk* de = argWith({L"で"});
            const std::wstring closest = advs.empty() ? std::wstring() : advs[0]->s;
            if (!gaThing && (EndsWith(LT, L"ばったり") || EndsWith(LT, L"ばったりと")) && Set(j, L"会", i, 1, L"au")) return true;
            if (!gaThing && a1 && a1 == de && (ClassOfEnd(de->noun) & (L | F)) && has({L"偶然", L"ばったり", L"たまたま", L"久しぶりに", L"待ち合わせ"}) && !has({L"事故", L"もの", L"催し", L"イベント"}) &&
                Set(j, L"会", i, 1, L"au")) return true;
            size_t ne = 0;
            while (ne < RC.size() && IsNounCh(RC[ne])) ++ne;
            const uint32_t nx = ne ? ClassOfEnd(std::wstring(RC.substr(0, ne))) : 0;
            if (!ga && !de && !a1 && adv({L"久しぶりに", L"ひさしぶりに", L"ぶりに"}) && !(nx & (E | W | M)) && Set(j, L"会", i, 1, L"au")) return true;
            if (kana() && (EndsWith(closest, L"ぴったり") || EndsWith(LT, L"ぴったり") || EndsWith(LT, L"ぴったりと")) && Set(j, L"合", i, 1, L"au")) return true;
        }
        // ---- 済む
        if ((bits & 32768) && rv.size() >= 2 && rv[0] == L'す' && std::wstring_view(L"むんままみめ").find(rv[1]) != std::wstring_view::npos && at(L"住", 1) &&
            !StartsAny(rv, {L"すまい", L"すみか"})) {
            view();
            bool sumu = false;
            if (a1 && a1 == args[0] && a1->part == L"で") {
                const std::wstring& nn = a1->noun;
                size_t q = nn.size();
                while (q > 0 && (IsNounCh(nn[q - 1]))) --q;
                const std::wstring w = nn.substr(q);
                const bool count = IsCounterText(w) && !EndsWith(w, L"人") && !EndsWith(w, L"泊");
                bool tail = false;                                     // (電話一本で, 書類一枚で)
                for (size_t x = 1; x < w.size() && !tail; ++x) if (IsNumCh(w[x])) tail = IsCounterText(w.substr(x)) && !EndsWith(w, L"人");
                if (count || tail || (ClassOfEnd(nn) & Y) ||
                    nounIs(a1, {L"お金", L"金", L"電話", L"メール", L"一言", L"ひとこと", L"これ", L"それ", L"あれ", L"だけ", L"謝罪", L"注意", L"冗談", L"少し", L"わずか", L"軽傷", L"けが", L"怪我",
                                L"最小限", L"最低限", L"罰金", L"示談", L"話", L"サイン", L"ハンコ", L"ネット", L"オンライン", L"郵送", L"短時間", L"無料", L"半額", L"格安", L"手ぶら", L"簡単", L"笑い話",
                                L"程度", L"被害", L"損", L"口頭", L"相談", L"書類", L"手作業", L"定額", L"割引", L"往復", L"片道"}))
                    sumu = true;
            }
            if (!sumu && (EndsWith(LT, L"ないで") || EndsWith(LT, L"なくて") || EndsWith(LT, L"ずに"))) sumu = true;
            if (!sumu && a1 && a1 == args[0] && part(a1, {L"が", L"は", L"も"}) &&
                nounIs(a1, {L"仕事", L"用事", L"食事", L"会計", L"手続き", L"注射", L"支払い", L"検査", L"式", L"挨拶", L"準備", L"宿題", L"買い物", L"会議", L"打ち合わせ", L"面接", L"試験", L"手術",
                            L"工事", L"掃除", L"洗濯", L"登録", L"申し込み", L"チェックイン", L"受付", L"健康診断", L"引っ越し", L"予約", L"夕飯", L"夕食", L"朝食", L"昼食"}))
                sumu = true;
            if (sumu && Set(j, L"済", i, 1, L"sumu")) return true;
        }
        // ---- のせる (a thing onto a thing)
        if ((bits & 32768) && rv.size() >= 3 && rv[0] == L'の' && rv[1] == L'せ' && at(L"乗", 1)) {
            view();
            static const Words onto = ParseEvidence(
                L"に:網 皿 お皿 鍋 屋根 台 棚 トレー ご飯 ごはん パン トースト 板 鉄板 フライパン 机 テーブル 荷台 カート 天板 はかり 秤 まな板 オーブン皿 ケーキ ラーメン うどん サラダ 豆腐 "
                L"クラッカー カレー そば お好み焼き ピザ アイス クッキングシート ベランダ 食パン ホットケーキ パンケーキ プレート コンロ 七輪 ホットプレート 白米 お茶漬け 丼");
            const Chunk* obj = argWith({L"を"});
            if (a1 && part(a1, {L"に", L"には"}) && (NounMatch(onto, a1->noun, NI) || (EndsWith(a1->noun, L"の上") && NounMatch(onto, a1->noun.substr(0, a1->noun.size() - 2), NI))) &&
                !(obj && (ClassOfEnd(obj->noun) & (P | A)))) {
                const bool roof = nounIs(a1, {L"屋根", L"荷台", L"棚", L"台", L"カート", L"机", L"テーブル", L"屋根の上"});
                if (roof ? Set(j, L"載", i, 1, L"noseru") : Set(j, rv.substr(0, 1), i, 1, L"noseru")) return true;
            }
        }
        // ---- 避ける
        if ((bits & 32768) && rv.size() >= 3 && rv[0] == L'さ' && rv[1] == L'け' && (at(L"裂", 1) || at(L"割", 1))) {
            view();
            const bool rip = at(L"裂", 1);
            const Chunk* obj = argWith({L"を"});
            bool avoid = false;
            if (rip) {
                const Chunk* ga = argWith({L"が"});
                avoid = obj || (!ga && a1 && part(a1, {L"は", L"も"}) && !has({L"破れ", L"縫", L"引っかけ", L"布", L"口"}));
            } else if (obj) {
                const bool slot = nounIs(obj, {L"時間", L"人員", L"人手", L"予算", L"労力", L"紙面", L"ページ", L"手間", L"費用", L"お金"});
                const bool described = obj->noun.size() > 2 || (LT.rfind(obj->s) != std::wstring::npos && LT.rfind(obj->s) >= 1 &&
                                                                std::wstring_view(L"いるのなた").find(LT[LT.rfind(obj->s) - 1]) != std::wstring_view::npos);
                avoid = !slot || (nounIs(obj, {L"時間"}) && described && !StartsAny(rv, {L"さけない", L"さけませ", L"さけな", L"さけそう"}));
            }
            if (avoid && Set(j, L"避", i, 1, L"sakeru")) return true;
        }
        // ---- 亡くなる
        if ((bits & 32768) && rv.substr(0, 3) == L"なくな" && (at(L"鳴", 1) || at(L"泣", 1) || kana() || at(L"無", 1))) {
            const bool odd = at(L"鳴", 1) || at(L"泣", 1);
            if (!odd && !kana()) at(L"無", 1);
            view();
            const bool being = a1 && a1 == args[0] && part(a1, {L"が", L"は", L"も"}) &&
                               (Told(a1->noun) || nounIs(a1, {L"犬", L"猫", L"ペット", L"愛犬", L"愛猫", L"ハムスター", L"うさぎ", L"ウサギ", L"インコ", L"曾祖父", L"曾祖母", L"俳優", L"歌手", L"作家"})) &&
                               !nounIs(a1, {L"人", L"客", L"お客さん", L"お客様", L"相手", L"友達", L"誰", L"みんな"});
            if (being && !StartsAny(rv, {L"なくなく"}) && Set(j, L"亡", i, 1, L"nakunaru")) return true;
            if (odd && StartsAny(rv, {L"なくなっ", L"なくなる", L"なくなり", L"なくなら"}) && Set(j, rv.substr(0, 1), i, 1, L"nakunaru")) return true;
        }
        // ---- 釣れる / 連れる
        if ((bits & 32768) && rv.size() >= 3 && rv[0] == L'つ' && rv[1] == L'れ' && (at(L"連", 1) || at(L"釣", 1))) {
            const bool take = at(L"連", 1);
            if (!take) at(L"釣", 1);
            view();
            const std::wstring_view go = rv.substr(0, 3) == L"つれて" ? (rv.size() > 3 ? rv.substr(3) : RV) : std::wstring_view();
            const bool goWith = StartsAny(go, {L"いく", L"いっ", L"いき", L"いけ", L"いこ", L"く", L"き", L"こ", L"って", L"行", L"来", L"帰", L"出", L"歩"});
            const bool fish = has({L"釣り", L"海釣り", L"船釣り", L"釣り堀", L"堤防", L"餌", L"エサ", L"ルアー", L"竿", L"釣り竿", L"釣りざお", L"魚", L"アジ", L"サバ", L"イワシ", L"鯛", L"ヒラメ", L"イカ", L"タコ",
                                   L"マグロ", L"カツオ", L"ハゼ", L"アユ", L"鮎", L"ワカサギ", L"ブラックバス", L"#匹", L"#尾", L"大物", L"釣果", L"釣り場", L"ヤマメ", L"イワナ"});
            const Chunk* obj = argWith({L"を"});
            if (take && fish && !obj && !goWith && !StartsAny(rv, {L"つれら"}) && StartsAny(rv, {L"つれた", L"つれる", L"つれな", L"つれま", L"つれて", L"つれそ", L"つれれ"}) &&
                !(a1 && Told(a1->noun)) && Set(j, L"釣", i, 1, L"tsureru")) return true;
            if (!take && goWith && !fish && Set(j, L"連", i, 1, L"tsureru")) return true;
        }
        // ---- かたる (to pass oneself off as)
        if ((bits & 2048) && rv.size() >= 3 && rv[0] == L'か' && rv[1] == L'た' && std::wstring_view(L"るっり").find(rv[2]) != std::wstring_view::npos && at(L"語", 2)) {
            view();
            if (a1 && a1->part == L"を" &&
                nounIs(a1, {L"銀行", L"警察", L"警察官", L"役所", L"市役所", L"区役所", L"業者", L"会社", L"大手", L"運営", L"公式", L"サポート", L"宅配", L"宅配便", L"息子", L"他人", L"本人", L"弁護士",
                            L"国税庁", L"税務署", L"メーカー", L"企業", L"ショップ", L"サイト", L"身分", L"名", L"有名人", L"年金事務所", L"社員", L"職員", L"関係者", L"知人", L"親族", L"公的機関", L"団体",
                            L"名前", L"局", L"庁", L"社", L"事務所", L"センター", L"店", L"警官"}) &&
                has({L"詐欺", L"偽", L"不審", L"フィッシング", L"迷惑メール", L"注意", L"被害", L"なりすまし", L"電話", L"メール", L"SMS", L"手口", L"男", L"犯人", L"偽サイト", L"ショートメール", L"女"}) &&
                Set(j, rv.substr(0, 1), i, 1, L"kataru")) return true;
        }
    }
    return false;
}


inline bool Decide1210(const Input1210& in, std::wstring& out, const wchar_t** why = nullptr) {
    if (in.reading.size() < 2 || in.t.empty() || in.bits == 0) return false;
    Decider d(in, &out);
    if (d.RunPatterns() || d.RunGroups()) {
        if (why) *why = d.why;
        return true;
    }
    return false;
}

} // namespace v1210
} // namespace vsense
