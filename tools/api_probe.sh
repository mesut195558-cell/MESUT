#!/bin/bash
# Logo indirme davranışı: boyut, Content-Length, HTTP sürümü, tekrar denemeleri
O=api_sonuc
mkdir -p $O
for id in 3566 611 549 645 1759; do
  for mode in "--http1.1" "--http2" ""; do
    for t in 1 2; do
      f="$O/l_${id}_${mode//-/}_$t.png"
      curl -s -L -m 30 $mode -D "$f.h" -o "$f" "https://sstats.net/assets/logos/$id.png"
      echo "id=$id mod=${mode:-varsayılan} deneme=$t boyut=$(wc -c < "$f") cl=$(grep -i '^content-length' "$f.h" | tr -d '\r' | awk '{print $2}') kod=$(head -1 "$f.h" | tr -d '\r') sunucu=$(grep -i '^server' "$f.h" | tr -d '\r')"
    done
  done
done
python3 - "$O" <<'PY'
import sys, os
from PIL import Image
o = sys.argv[1]
for f in sorted(os.listdir(o)):
    if f.endswith('.png'):
        try: im = Image.open(os.path.join(o, f)); im.load(); r = 'tamam %s' % (im.size,)
        except Exception as e: r = 'BOZUK %s' % e
        print(f, os.path.getsize(os.path.join(o, f)), r)
PY
