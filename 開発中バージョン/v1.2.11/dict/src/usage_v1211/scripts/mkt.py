r"""paths and helpers for tables"""
import os
N = os.path.dirname(os.path.abspath(__file__)); W = os.path.join(os.path.dirname(N), "v1210")
V = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10"; V11 = V.replace("v1.2.10", "v1.2.11"); U = V + r"\dict\src\usage_v1210"


def link(d):
    os.makedirs(d, exist_ok=True)
    for b in "addy_dict addy_en addy_net addy_extra addy_lm addy_stat".split():
        if not os.path.exists(f"{d}\\{b}.bin"): os.link(f"{W}\\lW\\d10\\{b}.bin", f"{d}\\{b}.bin")
