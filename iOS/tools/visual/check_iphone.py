"""Summarize a complete on-device B10 run from Documents/log.txt, without exporting other log lines."""
from pathlib import Path
import re
import sys

FRAME = re.compile(r'B10 frames sample=(\d+) fps=([\d.]+) over25ms=(\d+)/(\d+) maxMs=([\d.]+) level=(\d+) enhanced=(\d+) tuned=1')

def report(rows):
    frames = sum(row[3] for row in rows)
    # The app rounds each individual average to two decimal places.
    elapsed = sum(row[3] / row[1] for row in rows)
    fps = [row[1] for row in rows]
    print(f'Samples {int(rows[0][0])}-{int(rows[-1][0])}, {elapsed:.2f}s, {int(frames)} frames, '
          f'avg {frames / elapsed:.2f} fps, range {min(fps):.2f}-{max(fps):.2f} fps, '
          f'over 25ms {int(sum(row[2] for row in rows))}, max {max(row[4] for row in rows):.1f}ms')

def check(path):
    logs = path.read_text(encoding='utf-8', errors='replace')
    rows = [tuple(map(float, m.groups())) for m in FRAME.finditer(logs)][-20:]
    if [row[0] for row in rows] != list(range(1,21)):
        raise ValueError('Expected one complete 20-sample run from the tuned build')
    if any(row[1] <= 0 or row[2] > row[3] or row[3] <= 0 or row[5] not in range(4) or row[6] != 1 for row in rows):
        raise ValueError('Invalid data or enhanced graphics were off')
    report(rows)
    report(rows[1:])

if __name__ == '__main__':
    check(Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[2]/'build/iphone-tuned.log')
