#!/usr/bin/env python3
"""Masaüstü testleri için SStats biçiminde sahte yanıtlar ve logo PNG'leri üretir (tests/mock)."""
import json, os, random
from PIL import Image, ImageDraw
OUT = os.path.join(os.path.dirname(__file__), '..', 'tests', 'mock')
os.makedirs(OUT, exist_ok=True)
def key(url):
    u = url.split('://', 1)[1]
    for c in '/?&=:': u = u.replace(c, '_')
    return u
def put(url, obj):
    data = obj if isinstance(obj, (bytes, bytearray)) else json.dumps(obj, ensure_ascii=False).encode()
    open(os.path.join(OUT, key(url)), 'wb').write(data)
B = 'https://api.sstats.net'
random.seed(3)
leagues = [{'id': 203, 'name': 'Super Lig', 'country': {'code': 'TR', 'name': 'Turkey'}, 'seasons': [{'uid': 'a', 'year': 2025}, {'uid': 'b', 'year': 2026}]},
           {'id': 39, 'name': 'Premier League', 'country': {'code': 'GB', 'name': 'England'}, 'seasons': [{'uid': 'c', 'year': 2026}]},
           {'id': 140, 'name': 'La Liga', 'country': {'code': 'ES', 'name': 'Spain'}, 'seasons': [{'uid': 'd', 'year': 2026}]},
           {'id': 999, 'name': 'Regional', 'country': {'code': 'XX', 'name': 'Narnia'}, 'seasons': [{'uid': 'e', 'year': 2026}]}]
put(B + '/Leagues', {'status': 'OK', 'count': len(leagues), 'data': leagues})
cols = [((200, 16, 46), (255, 255, 255)), ((250, 200, 0), (0, 40, 120)), ((0, 60, 160), (255, 255, 255)), ((120, 20, 50), (90, 170, 230)),
        ((0, 120, 60), (255, 255, 255)), ((240, 120, 0), (20, 20, 20)), ((20, 20, 24), (255, 255, 255)), ((255, 255, 255), (200, 0, 0))]
names = ['Galata Kırmızı', 'Fener Sarı', 'Beşik Mavi', 'Trabzon Bordo', 'Konya Yeşil', 'Adana Turuncu', 'Kartal Siyah', 'Sivas Beyaz']
teams = []
for i, n in enumerate(names):
    tid = 600 + i
    logo = 'https://media.mock/logos/%d.png' % tid
    teams.append({'id': tid, 'name': n, 'logoUrl': logo, 'country': {'code': 'TR', 'name': 'Turkey'}})
    im = Image.new('RGBA', (128, 128), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    a, b = cols[i]
    d.polygon([(14, 10), (114, 10), (114, 70), (64, 120), (14, 70)], fill=a + (255,), outline=b + (255,))
    d.rectangle([14, 40, 114, 56], fill=b + (255,))
    import io; buf = io.BytesIO(); im.save(buf, 'PNG'); put(logo, buf.getvalue())
games = []
gid = 9000
for i in range(len(teams)):
    for j in range(len(teams)):
        if i != j and random.random() < 0.3:
            games.append({'id': gid, 'homeTeam': teams[i], 'awayTeam': teams[j], 'status': 8}); gid += 1
put(B + '/Games/list?LeagueId=203&Year=2026&Limit=500', {'status': 'OK', 'data': games})
first = ['Mauro', 'Edin', 'Dusan', 'Kerem', 'Arda', 'Fred', 'Lucas', 'Victor', 'Baris', 'Ferdi', 'Ismail', 'Orkun', 'Ugurcan', 'Davinson', 'Abdulkerim', 'Kaan', 'Yunus', 'Salih']
last = ['Icardi', 'Dzeko', 'Tadic', 'Akturkoglu', 'Guler', 'Rodrigues', 'Torreira', 'Osimhen', 'Yilmaz', 'Kadioglu', 'Yuksek', 'Kokcu', 'Cakir', 'Sanchez', 'Bardakci', 'Ayhan', 'Akgun', 'Ozcan']
form = ['4-2-3-1', '4-3-3', '4-4-2', '3-5-2']
for i, t in enumerate(teams):
    tid = t['id']; g = 9500 + i
    put(B + '/Games/list?Team=%d&Ended=true&Order=-1&Limit=4' % tid, {'status': 'OK', 'data': [{'id': g, 'homeTeam': t, 'awayTeam': teams[(i + 1) % 8]}]})
    f = form[i % 4]
    lines = [1] + [int(c) for c in f.split('-')]
    lp = []; ps = []
    pidBase = tid * 100
    k = 0
    for row, n in enumerate(lines):
        for col in range(n):
            pos = 'G' if row == 0 else ('D' if row == 1 else ('F' if row == len(lines) - 1 else 'M'))
            pid = pidBase + k
            lp.append({'teamId': tid, 'playerId': pid, 'playerName': '%s %s' % (random.choice(first)[0] + '.', random.choice(last)), 'number': [1, 2, 4, 5, 3, 6, 8, 10, 7, 11, 9][k] if k < 11 else k + 1,
                       'position': pos, 'grid': '%d:%d' % (row + 1, col + 1), 'startXI': True})
            ps.append({'playerId': pid, 'rating': round(random.uniform(6.2, 7.9), 1)})
            k += 1
    for s in range(7):
        pid = pidBase + 20 + s
        lp.append({'teamId': tid, 'playerId': pid, 'playerName': 'Yedek %d' % (s + 1), 'number': 30 + s, 'position': 'GDDMMFF'[s], 'grid': '', 'startXI': False})
    other = teams[(i + 1) % 8]
    put(B + '/Games/%d' % g, {'status': 'OK', 'data': {'game': {'id': g, 'homeTeam': t, 'awayTeam': other}, 'lineups': {'homeFormation': f, 'awayFormation': '4-4-2'},
                                                      'lineupPlayers': lp, 'playerStats': ps}})
    put(B + '/Games/glicko/%d' % g, {'status': 'OK', 'data': {'glicko': {'homeRating': 1450 + i * 40, 'homeRd': 50, 'awayRating': 1500, 'awayRd': 50}}})
    put(B + '/Players/list?teamId=%d&limit=60' % tid, {'status': 'OK', 'data': [{'id': pidBase + k2, 'name': 'x', 'height': str(random.randint(172, 196)), 'birthDate': '%d-03-01' % random.randint(1990, 2005)} for k2 in range(27)]})
print('mock dosyaları:', len(os.listdir(OUT)))
