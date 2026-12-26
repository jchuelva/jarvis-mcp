"""Publish a small public fixture cache from all 20 ESPN LaLiga schedules.
Only replace the previous cache when every team's schedule has been verified.
No tokens, private data, or computer at home are needed.
"""
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime, timedelta, timezone
from pathlib import Path
from urllib.request import Request, urlopen
import json
BASE="https://site.api.espn.com/apis/site/v2/sports/soccer/"
now=datetime.now(timezone.utc)
season=now.year-(now.month<7)
def fetch(url):
    with urlopen(Request(url,headers={"Accept":"application/json","Accept-Encoding":"identity","User-Agent":"JARVIS-calendar/1.0"}),timeout=15) as r:
        raw=r.read(2*1024*1024+1)
        if len(raw)>2*1024*1024: raise ValueError("Too much data")
        return json.loads(raw)
def dt(s):
    return datetime.fromisoformat(s.replace("Z","+00:00"))
def get_teams():
    d=fetch(f"https://site.api.espn.com/apis/v2/sports/soccer/esp.1/standings?season={season}")
    assert d["season"]["year"]==season
    teams=[x["team"] for x in d["children"][0]["standings"]["entries"]]
    assert len(teams)==20 and len({t["id"] for t in teams})==20
    return teams
def fixtures(t):
    teamid=t["id"]
    d=fetch(BASE+f"esp.1/teams/{teamid}/schedule?fixture=true&season={season}")
    result=[]
    assert isinstance(d["events"],list)
    for e in d["events"]:
        c=e["competitions"][0]
        status=(c.get("status") or e.get("status") or {}).get("type",{})
        if status.get("state")!="pre" or status.get("completed"): continue
        if status.get("name") not in {"STATUS_SCHEDULED","STATUS_TBD","STATUS_TIME_TBD"}: continue
        date=e.get("date") or c.get("date")
        timestamp=dt(date)
        valid=e.get("timeValid",c.get("timeValid",False)) is True and status["name"]=="STATUS_SCHEDULED"
        if timestamp<now-timedelta(days=1) or timestamp>now+timedelta(days=45): continue
        sides=[{"homeAway":x["homeAway"],"team":{"id":x["team"]["id"],"displayName":x["team"]["displayName"]}} for x in c["competitors"]]
        assert len(sides)==2 and {x["homeAway"] for x in sides}=={"home","away"}
        assert teamid in {x["team"]["id"] for x in sides}
        result.append({"id":e["id"],"date":date,"timeValid":valid,"competitions":[{"status":{"type":status},"competitors":sides}]})
    print(t["displayName"],len(result),flush=True)
    return result
def main():
    teams=get_teams()
    with ThreadPoolExecutor(max_workers=5) as pool:
        schedules=list(pool.map(fixtures,teams))
    by_id={}; sightings={}
    ids={t["id"] for t in teams}
    for schedule in schedules:
        for e in schedule:
            if not {x["team"]["id"] for x in e["competitions"][0]["competitors"]}<=ids:
                continue
            if e["id"] in by_id:
                assert by_id[e["id"]]["date"]==e["date"],"Conflicting kick-off times"
            by_id[e["id"]]=e
            sightings[e["id"]]=sightings.get(e["id"],0)+1
    # Some sources omit one team's away matches: do not call the combined
    # calendar complete without two independently observed copies per fixture.
    assert all(n==2 for n in sightings.values()),"Incomplete per-team fixture coverage"
    events=sorted(by_id.values(),key=lambda x:dt(x["date"]))
    data={"schema":1,"generated_at":int(now.timestamp()),"season":season,
          "source":"ESPN team schedules","complete":True,"teams":[{"id":t["id"],"name":t["displayName"],"short":t.get("shortDisplayName",""),"abbreviation":t.get("abbreviation","")} for t in teams],
          "events":events}
    raw=json.dumps(data,ensure_ascii=False,separators=(",",":")).encode()
    assert len(raw)<80000
    path=Path("data/laliga.json");path.parent.mkdir(exist_ok=True);path.write_bytes(raw)
    print("Validated 20 clubs;",len(events),"distinct upcoming fixtures;",len(raw),"bytes",flush=True)
if __name__=="__main__": main()
