#!/usr/bin/env python3
"""Public TVmaze episode/season premiere cache, CC BY-SA. Not a VOD catalog.
Only publish a new snapshot when all 14 date requests complete successfully.
No credentials, personal history or IMDb ratings are published.
"""
from datetime import datetime, timedelta, timezone
from pathlib import Path
from urllib.request import Request, urlopen
from zoneinfo import ZoneInfo
import json, time

SOURCE = 'https://api.tvmaze.com/schedule/web'
PROVIDERS = {'netflix':'Netflix', 'hbo max':'HBO Max', 'max':'HBO Max',
             'disney+':'Disney+', 'disney plus':'Disney+', 'peacock':'Peacock',
             'prime video':'Prime Video', 'amazon prime video':'Prime Video',
             'apple tv+':'Apple TV+', 'apple tv':'Apple TV+'}

def fetch(day):
    url=SOURCE+'?date='+day.isoformat()
    req=Request(url,headers={'Accept':'application/json','User-Agent':'JARVIS-personal-calendar/1.0'})
    with urlopen(req,timeout=20) as r:
        raw=r.read(8*1024*1024+1)
    if len(raw)>8*1024*1024: raise ValueError('oversized response')
    data=json.loads(raw)
    if not isinstance(data,list): raise ValueError('expected episode array')
    return data

def entries(data, day):
    day=day.isoformat()
    for e in data:
        if not isinstance(e,dict): raise ValueError('invalid episode')
        show=(e.get('_embedded') or {}).get('show') or e.get('show')
        if not isinstance(show,dict): raise ValueError('episode missing show')
        web=show.get('webChannel') or {}
        provider=PROVIDERS.get(str(web.get('name','')).strip().casefold())
        if not provider: continue
        if e.get('airdate')!=day: continue
        season=e.get('season'); number=e.get('number')
        if not isinstance(season,int) or season<1 or number!=1: continue
        if e.get('type') not in (None,'regular'): continue
        country=(web.get('country') or {}).get('code') or 'international_unverified'
        if country not in ('ES','US','international_unverified'): continue
        title=show.get('name'); ep_id=e.get('id'); show_id=show.get('id')
        if not isinstance(title,str) or not title.strip() or not isinstance(ep_id,int) or not isinstance(show_id,int): continue
        yield {'date':day,'platform':provider,'territory':country,'title':title[:180],
               'season':season,'kind':'new_series' if season==1 else 'new_season',
               'tvmaze_id':show_id,'episode_id':ep_id,'source_url':f'https://www.tvmaze.com/shows/{show_id}'}

def collect(now,fetcher=fetch):
    monday=now.astimezone(ZoneInfo('Europe/Madrid')).date()
    monday-=timedelta(days=monday.weekday())
    days=[monday+timedelta(days=n) for n in range(14)]
    found={}
    for day in days:
        data=fetcher(day)
        for entry in entries(data,day):
            found[entry['episode_id']]=entry
        print(day, len(data), 'episodes checked',flush=True)
    events=sorted(found.values(),key=lambda x:(x['date'],x['platform'],x['title']))
    return {'schema':1,'generated_at':int(now.timestamp()),'from':days[0].isoformat(),
            'through':days[-1].isoformat(),'complete_days':14,'source':'TVmaze web episode schedule',
            'attribution':'TVmaze, https://www.tvmaze.com/ (CC BY-SA 4.0)',
            'license_url':'https://creativecommons.org/licenses/by-sa/4.0/',
            'scope':'Season premieres only; not movies or a complete streaming catalog. International does not confirm availability in Spain. US is US only.',
            'events':events}

def main():
    def paced(day):
        time.sleep(0.6)
        return fetch(day)
    result=collect(datetime.now(timezone.utc),paced)
    raw=json.dumps(result,ensure_ascii=False,separators=(',',':')).encode()
    assert len(raw)<80000, 'cache exceeds memory budget'
    path=Path('data/streaming-premieres.json');path.parent.mkdir(exist_ok=True)
    tmp=path.with_suffix('.tmp');tmp.write_bytes(raw);tmp.replace(path)
    print('Verified',len(result['events']),'TVmaze premiere events;',len(raw),'bytes',flush=True)

if __name__=='__main__': main()
