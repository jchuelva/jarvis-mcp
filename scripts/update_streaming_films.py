#!/usr/bin/env python3
"""Read factual title/platform/date metadata from Decine21's public premiere cards.
Only dates on the platform's explicit movie-premiere cards count (NOT RSS pubDate).
This is a small partial editorial calendar, not a complete catalogue.
"""
from datetime import date, datetime, timedelta, timezone
from html.parser import HTMLParser
from urllib.parse import urljoin, urlsplit
from urllib.request import Request, urlopen
from pathlib import Path
from zoneinfo import ZoneInfo
import json, re

URL='https://decine21.com/rss/'
SECTIONS={'tab-371-16':'Netflix','tab-371-17':'HBO Max','tab-371-24':'Prime Video','tab-371-27':'Disney+','tab-371-28':'Apple TV+'}

class Cards(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.stack=[];self.seen=set();self.rows={p:[] for p in SECTIONS.values()};self.card=None;self.title=False
    def handle_starttag(self,tag,attrs):
        a=dict(attrs)
        if tag=='div':
            previous=self.stack[-1] if self.stack else None
            current=SECTIONS.get(a.get('id'),previous)
            self.stack.append(current)
            if a.get('id') in SECTIONS:self.seen.add(current)
        platform=self.stack[-1] if self.stack else None
        if platform and tag=='article' and 'tab-item' in a.get('class','').split():
            if self.card is not None:raise ValueError('unexpected nested article')
            self.card={'platform':platform,'title':'','date':'','url':''};self.title=False
        if self.card is None:return
        if tag=='h3':self.title=True
        if self.title and tag=='a':self.card['url']=a.get('href','')
        if tag=='time' and a.get('datetime'):
            raw=a['datetime']
            if re.fullmatch(r'\d{4}-\d{2}-\d{2}T[^\s]+',raw):
                self.card['date']=date.fromisoformat(raw[:10]).isoformat()
    def handle_data(self,data):
        if self.card is not None and self.title:self.card['title']+=data
    def handle_endtag(self,tag):
        if tag=='h3':self.title=False
        if tag=='article' and self.card is not None:
            c=self.card;self.card=None;self.title=False
            c['title']=' '.join(c['title'].split());c['url']=urljoin(URL,c['url'])
            u=urlsplit(c['url'])
            if c['title'] and len(c['title'])<=180 and u.scheme=='https' and u.hostname=='decine21.com' and u.path.startswith('/peliculas/'):
                self.rows[c['platform']].append(c)
        if tag=='div' and self.stack:self.stack.pop()

def parse(html,now):
    p=Cards();p.feed(html);p.close()
    expected=set(SECTIONS.values())
    if p.seen!=expected or any(not p.rows[x] for x in expected):raise ValueError('platform cards not all recognized')
    monday=now.astimezone(ZoneInfo('Europe/Madrid')).date();monday-=timedelta(days=monday.weekday())
    last=monday+timedelta(days=13);events=[];coverage={}
    for platform,rows in p.rows.items():
        seen=set();undated=0
        for row in rows:
            ident=row['url']
            if ident in seen:continue
            seen.add(ident)
            if not row['date']:undated+=1;continue
            if monday.isoformat()<=row['date']<=last.isoformat():
                events.append({'platform':platform,'title':row['title'],'date':row['date'],'kind':'movie','territory':'ES_editorial','source_url':row['url']})
        coverage[platform]={'cards':len(seen),'undated':undated}
    events.sort(key=lambda e:(e['date'],e['platform'],e['title']))
    return {'schema':1,'generated_at':int(now.timestamp()),'from':monday.isoformat(),'through':last.isoformat(),
            'source':'Decine21 - Estrenos Películas','source_url':URL,'coverage':coverage,
            'scope':'Selected Spanish editorial movie premiere cards; not complete. Dates from time elements, never RSS publication dates. Peacock not included.',
            'events':events}

def main():
    with urlopen(Request(URL,headers={'User-Agent':'JARVIS-personal-calendar/1.0','Accept':'text/html'}),timeout=25) as r:
        raw=r.read(3*1024*1024+1)
    if len(raw)>3*1024*1024:raise ValueError('oversized source')
    d=parse(raw.decode('utf-8'),datetime.now(timezone.utc))
    payload=json.dumps(d,ensure_ascii=False,separators=(',',':')).encode()
    if len(payload)>22000:raise ValueError('oversized cache')
    path=Path('data/streaming-films.json');path.parent.mkdir(exist_ok=True)
    tmp=path.with_suffix('.tmp');tmp.write_bytes(payload);tmp.replace(path)
    print('Decine21',d['coverage'],'events',len(d['events']),'bytes',len(payload),flush=True)

if __name__=='__main__':main()
