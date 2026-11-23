"""Tim chan cam bien tu log cua tools/pinscan (dinh dang "chan:gia_tri ...").

Doc cong COM 2 pha (vi du: de sang, roi che tay), voi moi chan tinh trung vi
cua tung pha va do on dinh (do lech giua phan vi 25 va 75). Chan nao co trung vi
doi manh giua 2 pha VA on dinh trong tung pha la chan cua cam bien.

Dung (dong monitor cua pio truoc de nha cong COM):
  python pinscan_stats.py --port COM7 --label1 sang --label2 che --seconds 12
Dung lai tren log da luu:
  python pinscan_stats.py --file log.txt
"""
import argparse
import re
import statistics
import sys
import time

PAIR = re.compile(r"(\d+):(\d+)")


def parse_line(line):
    return {int(p): int(v) for p, v in PAIR.findall(line)}


def collect_serial(port, seconds, baud=115200):
    import serial  # pyserial

    rows = []
    with serial.Serial(port, baud, timeout=1) as s:
        s.reset_input_buffer()
        end = time.time() + seconds
        while time.time() < end:
            raw = s.readline().decode("utf-8", errors="replace").strip()
            row = parse_line(raw)
            if len(row) >= 5:
                rows.append(row)
    return rows


def per_pin(rows):
    out = {}
    for row in rows:
        for p, v in row.items():
            out.setdefault(p, []).append(v)
    return out


def quart(vals):
    s = sorted(vals)
    n = len(s)
    return s[n // 4], s[(3 * n) // 4]


def report(a, b, label1, label2, top=5):
    pa, pb = per_pin(a), per_pin(b)
    cand = []
    for p in sorted(set(pa) & set(pb)):
        if len(pa[p]) < 3 or len(pb[p]) < 3:
            continue
        ma, mb = statistics.median(pa[p]), statistics.median(pb[p])
        qa, qb = quart(pa[p]), quart(pb[p])
        spread = max(qa[1] - qa[0], qb[1] - qb[0])
        change = abs(ma - mb)
        # diem tot = doi lon, on dinh (spread nho so voi doi)
        score = change - 2 * spread
        cand.append((score, p, ma, mb, change, spread))
    cand.sort(reverse=True)
    print(f"{'chan':>5} {label1:>10} {label2:>10} {'doi':>7} {'dao dong':>9}")
    for score, p, ma, mb, change, spread in cand[:top]:
        print(f"{p:>5} {ma:>10.0f} {mb:>10.0f} {change:>7.0f} {spread:>9.0f}")
    if cand and cand[0][0] > 150:
        _, p, ma, mb, *_ = cand[0]
        print(f"\n=> Nhieu kha nang la chan {p}: {label1}={ma:.0f}, {label2}={mb:.0f}")
    else:
        print("\n=> Chua co chan nao doi du manh va on dinh; thu lai (che ky hon, giu yen).")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port")
    ap.add_argument("--seconds", type=int, default=12)
    ap.add_argument("--label1", default="pha1")
    ap.add_argument("--label2", default="pha2")
    ap.add_argument("--file", help="log co 2 khoi cach nhau dong trong")
    args = ap.parse_args()

    if args.file:
        blocks = open(args.file, encoding="utf-8").read().split("\n\n")
        rows = [[parse_line(l) for l in blk.splitlines()] for blk in blocks if blk.strip()]
        rows = [[r for r in blk if len(r) >= 5] for blk in rows]
        if len(rows) < 2:
            sys.exit("File can 2 khoi cach nhau bang 1 dong trong")
        report(rows[0], rows[1], args.label1, args.label2)
        return
    if not args.port:
        sys.exit("Can --port COMx (hoac --file)")
    input(f"Pha 1 ({args.label1}): dat cam bien o trang thai nay, giu yen, bam Enter... ")
    a = collect_serial(args.port, args.seconds)
    print(f"  {len(a)} dong")
    input(f"Pha 2 ({args.label2}): doi sang trang thai thu hai, giu yen, bam Enter... ")
    b = collect_serial(args.port, args.seconds)
    print(f"  {len(b)} dong\n")
    report(a, b, args.label1, args.label2)


if __name__ == "__main__":
    main()
