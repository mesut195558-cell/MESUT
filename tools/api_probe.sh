#!/bin/bash
# SStats takım/logo uç noktalarını yoklar; yanıtları ve indirilebilen logoları api_sonuc/ altına koyar
K=${SSTATS_KEY:-s5fatd4r9wf8f0rv}
O=api_sonuc
mkdir -p $O
get() { curl -s -m 30 -H "Authorization: ApiKey $K" "https://api.sstats.net$1" -o "$O/$2"; echo "$2 $(wc -c < "$O/$2") bayt"; }
get "/Teams/645" team_645.json
get "/Teams/611" team_611.json
get "/Teams/list?Name=Galatasaray&Limit=5" teams_list_gs.json
get "/Teams/list?Country=Turkey&Limit=40" teams_list_tr.json
get "/Ls/Teams?name=Galatasaray" ls_gs.json
get "/Ls/Teams?name=Fenerbahce" ls_fb.json
python3 - "$O" <<'PY'
import json, sys, os, re, subprocess
o = sys.argv[1]
urls = set()
for f in os.listdir(o):
    if not f.endswith('.json'): continue
    try: t = open(os.path.join(o, f), encoding='utf-8').read()
    except Exception: continue
    for m in re.finditer(r'"logoUrl"\s*:\s*"([^"]+)"', t): urls.add(m.group(1))
print('logoUrl örnekleri:', list(urls)[:12])
i = 0
for u in list(urls)[:8]:
    cands = [u] if u.startswith('http') else [
        'https://api.sstats.net/' + u.lstrip('/'),
        'https://lsm-static-prod.livescore.com/medium/' + u.lstrip('/'),
        'https://static.livescore.com/content/team/' + u.lstrip('/'),
        'https://www.flashscore.com/res/image/data/' + u.lstrip('/'),
    ]
    for c in cands:
        fn = os.path.join(o, 'logo_%d' % i); i += 1
        r = subprocess.run(['curl', '-s', '-L', '-m', '20', '-o', fn, '-w', '%{http_code} %{content_type}', c], capture_output=True, text=True)
        sz = os.path.getsize(fn) if os.path.exists(fn) else 0
        print('LOGO', r.stdout, sz, c)
PY
