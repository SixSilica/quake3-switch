#!/usr/bin/env python3
"""Builds the map list that the Switch map browser downloads.

The list comes from lvlworld.com (..::LvL) and is built once here, so that the
game doesn't have to read LvL's list pages on every Switch. LvL's admin asked
for that, for pauses between requests and for backing off on HTTP 429.

usage: build_map_index.py FOLDER
FOLDER holds index.txt and state.json from the last run, and is updated.
"""

import datetime
import hashlib
import html
import json
import os
import re
import sys
import time
import unicodedata
import urllib.error
import urllib.request

SITE = os.environ.get('MAP_SITE', 'https://lvlworld.com')
DELAY = float(os.environ.get('MAP_DELAY', '5'))        # seconds between requests
AGENT = 'ioquake3nx-map-browser (+https://github.com/SixSilica/quake3-switch)'
RATINGS_DAYS = 7                                         # ratings and featured maps

# LvL's list for each game type. The game knows them by their place here
# (type_items in code/q3_ui/ui_maps.c), so only add to the end
TYPES = ('dm', 'tourney', 'teamdm', 'ctf', 'teamarena', 'cpma', 'ra3')

last_request = 0.0


def fetch(path):
    """One page, never faster than DELAY, waiting longer each time it is refused."""
    global last_request
    wait = 60
    for attempt in range(5):
        time.sleep(max(0.0, last_request + DELAY - time.monotonic()))
        last_request = time.monotonic()
        request = urllib.request.Request(SITE + '/' + path, headers={'User-Agent': AGENT})
        try:
            with urllib.request.urlopen(request, timeout=60) as response:
                return response.read().decode('utf-8', 'replace')
        except urllib.error.HTTPError as error:
            if error.code not in (429, 503) or attempt == 4:
                raise
            asked = error.headers.get('Retry-After', '')
            pause = int(asked) if asked.isdigit() else wait
            if pause > 900:
                raise
            print(f'{path}: HTTP {error.code}, waiting {pause} seconds', flush=True)
            time.sleep(pause)
            wait *= 2


def plain(text, limit):
    """Page text as plain letters that the game's font can draw."""
    text = html.unescape(re.sub(r'<[^>]*>', '', text))
    for old, new in (('"', "'"), ('\u2018', "'"), ('\u2019', "'"), ('\u201c', "'"),
                     ('\u201d', "'"), ('\u2013', '-'), ('\u2014', '-'), ('\\', '/'),
                     (';', ','), ('^', ''), ('\u00d8', 'O'), ('\u00f8', 'o'), ('\u00df', 's')):
        text = text.replace(old, new)
    text = unicodedata.normalize('NFKD', text)
    text = ''.join(c for c in text if not unicodedata.combining(c))
    text = ' '.join(text.split())
    return ''.join(c if ' ' <= c < '\x7f' else '?' for c in text)[:limit]


def safe_name(name):
    return (0 < len(name) < 64 and name[0] != '.' and '..' not in name
            and all(' ' <= c < '\x7f' and c not in '/\\"\';%?#<>|*:' for c in name))


def parse_cards(page):
    """The maps on one of the list pages."""
    maps = []
    for card in re.findall(r'<a class="sUnit.*?</a>', page, re.S):
        number = re.search(r'href="[^"]*id:(\d+)"', card)
        zip_name = re.search(r'src="/levels/([^/"]+)/', card)
        label = re.search(r'title="([^"]*)"', card)
        if not (number and zip_name and label):
            continue
        zip_name = html.unescape(zip_name.group(1))
        if not safe_name(zip_name):
            continue
        title, by, author = html.unescape(label.group(1)).rpartition(' by ')
        if not by:
            title, author = author, ''
        entry = {'id': int(number.group(1)), 'zip': zip_name,
                 'title': plain(html.escape(title), 47), 'author': plain(html.escape(author), 31),
                 'rating': -1, 'votes': 0, 'featured': 0, 'types': 0}
        rating = re.search(r'<b>([\d.]+)</b>\s*<i>/ 5</i>\s*(?:\((\d+))?', card)
        if rating:
            entry['rating'] = int(float(rating.group(1)) * 100 + 0.5)
            entry['votes'] = int(rating.group(2) or 0)
        maps.append(entry)
    return maps


def groups(page):
    found = re.search(r'<i>of</i>\s*(\d+)', page)
    return int(found.group(1)) if found else 1


def pages(path):
    """Every page of a list, one at a time."""
    number = 1
    while True:
        page = fetch(path if number == 1 else f'{path}/{number}')
        cards = parse_cards(page)
        yield cards
        if not cards or number >= groups(page):
            return
        number += 1


def read_index(path):
    maps = []
    try:
        with open(path, encoding='ascii') as f:
            if f.readline() != 'maps-index 2\n':
                return []
            for line in f:
                fields = line.rstrip('\n').split('\t')
                number, zip_name, title, author, rating, votes, featured = fields[:7]
                maps.append({'id': int(number), 'zip': zip_name, 'title': title, 'author': author,
                             'rating': int(rating), 'votes': int(votes), 'featured': int(featured),
                             # older lists don't have the game types
                             'types': int(fields[7]) if len(fields) > 7 else 0})
    except FileNotFoundError:
        pass
    return maps


def write_index(path, maps):
    with open(path, 'w', encoding='ascii', newline='\n') as f:
        f.write('maps-index 2\n')
        for m in maps:
            f.write('%(id)d\t%(zip)s\t%(title)s\t%(author)s\t%(rating)d\t%(votes)d\t%(featured)d\t%(types)d\n' % m)


def add_new(maps):
    """Reads the newest reviews until it reaches ones it already has."""
    known = {m['id'] for m in maps}
    new = []
    for cards in pages('reviews'):
        if not cards:
            sys.exit('No maps found on a list page: has the site changed?')
        fresh = [m for m in cards if m['id'] not in known]
        new += fresh
        known.update(m['id'] for m in fresh)
        if maps and len(fresh) < len(cards):
            break
    print(f'{len(new)} new maps')
    return new + maps


def add_ratings(maps):
    by_id = {m['id']: m for m in maps}
    tiers = []
    for name in re.findall(r'<a href="/topmaps/(\d+)"', fetch('topmaps')):
        if name not in tiers:
            tiers.append(name)
    if not tiers:
        sys.exit('No rating tiers found: has the site changed?')
    rated = 0
    for tier in tiers:
        for cards in pages(f'topmaps/{tier}'):
            for card in cards:
                if card['id'] in by_id and card['rating'] >= 0:
                    by_id[card['id']].update(rating=card['rating'], votes=card['votes'])
                    rated += 1
    print(f'{rated} ratings')

    featured = [card['id'] for cards in pages('featured') for card in cards]
    if featured:
        for m in maps:
            m['featured'] = 0
        for place, number in enumerate(featured, 1):
            if number in by_id and not by_id[number]['featured']:
                by_id[number]['featured'] = place
    print(f'{len(featured)} featured maps')


def add_types(maps, new):
    """Reads the list of each game type: all of it, or just as far as the new maps."""
    by_id = {m['id']: m for m in maps}
    for place, name in enumerate(TYPES):
        listed = 0
        for cards in pages(name):
            for card in cards:
                if card['id'] in by_id:
                    by_id[card['id']]['types'] |= 1 << place
                    listed += 1
            if new and not any(card['id'] in new for card in cards):
                break
        if not listed:
            sys.exit(f'No maps found for {name}: has the site changed?')
        print(f'{name}: read {listed} maps', flush=True)


def main():
    folder = sys.argv[1]
    index_path = os.path.join(folder, 'index.txt')
    state_path = os.path.join(folder, 'state.json')
    maps = read_index(index_path)
    try:
        with open(state_path) as f:
            state = json.load(f)
    except (FileNotFoundError, ValueError):
        state = {}

    feed = hashlib.sha256(fetch('xml/lvl.xml').encode()).hexdigest()
    today = datetime.date.today()
    checked = state.get('ratings')
    stale = not maps or not checked or (today - datetime.date.fromisoformat(checked)).days >= RATINGS_DAYS
    typed = maps and state.get('types') == list(TYPES)
    if maps and feed == state.get('feed') and not stale and typed:
        print('Nothing has changed')
        return

    # nothing is written unless all of it could be read
    if not maps or feed != state.get('feed'):
        known = {m['id'] for m in maps}
        maps = add_new(maps)
        new = {m['id'] for m in maps} - known
    else:
        new = set()
    if new or not typed:
        add_types(maps, new if typed else None)
        state['types'] = list(TYPES)
    if stale:
        add_ratings(maps)
        state['ratings'] = today.isoformat()
    state['feed'] = feed

    write_index(index_path, maps)
    with open(state_path, 'w') as f:
        json.dump(state, f)
    print(f'{len(maps)} maps listed')


if __name__ == '__main__':
    main()
