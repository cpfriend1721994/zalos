#!/usr/bin/env bash
set -euo pipefail
out="${1:-assets/banks}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$out"
rm -f "$out"/*.png
curl -sS --fail --max-time 60 -o "$tmp/banks.json" https://api.vietqr.io/v2/banks
python3 - "$tmp/banks.json" "$out/banks.json" <<'PY'
import json, sys
data = json.load(open(sys.argv[1]))["data"]
rows = sorted(
    ({"bin": str(b["bin"]), "code": b["code"], "name": b["name"], "shortName": b["shortName"], "logo": b["logo"]} for b in data),
    key=lambda r: r["bin"],
)
json.dump(rows, open(sys.argv[2], "w", encoding="utf-8"), ensure_ascii=False, indent=1)
print(len(rows))
PY
python3 -c 'import json,sys; [print(r["bin"], r["logo"]) for r in json.load(open(sys.argv[1]))]' "$out/banks.json" | while read -r bin logo; do
    curl -sS --fail --max-time 60 -o "$tmp/$bin.img" "$logo"
    magick "$tmp/$bin.img" -background none -alpha on -resize x96 -colors 256 -dither None -strip "PNG8:$out/$bin.png"
done
ls "$out" | wc -l
