共起表（colloc_v121_verbs / nouns / daily）の生成元（参考保存）

  verbs\   gen.py, run.py, spec_01〜05.txt   → colloc_v121_verbs_*.tsv
  nouns\   gen_nouns.py, dsl\01〜04.txt       → colloc_v121_nouns_*.tsv
  daily\   gen_daily.py, p01〜p07.dsl         → colloc_v121_daily_*.tsv

注意
- これらのスクリプトは作業用フォルダーのパスを前提に書かれており、そのままでは動きません（出力先などを直してから使う）。
- 再生成すると TSV を丸ごと書き直します。生成後に TSV を直接直した 2 行（他の表との衝突の解消）が戻るので、
  再生成したら次の 2 行を削除してから build_v121_colloc.py check を通してください。
    colloc_v121_daily_2.tsv   せき	席	かえ	かえ	を	A      （verbs の 席を替え と衝突）
    colloc_v121_verbs_20.tsv  こし	腰	かけ	かけ …         （daily の 腰を掛け と衝突）
- 続きを足すだけなら、TSV を新しいファイルで追加するか gen_colloc_extra.py に追記する方が簡単です。