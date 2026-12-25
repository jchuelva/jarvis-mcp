"""Check the public, undocumented ESPN source before the firmware build.
No secrets, no paid API and no user-specific data. Only public fixture fields.
"""
import concurrent.futures
import datetime as dt
import json
import urllib.request
from zoneinfo import ZoneInfo
from pathlib import Path

base = "https://site.api.espn.com/apis/site/v2/sports/soccer/"
today = dt.datetime.now(ZoneInfo("Europe/Madrid")).date()
end = today + dt.timedelta(days=14)
targets = {
    "Sevilla": (base + "all/teams/243/schedule?fixture=true&lang=es&region=es", "243"),
    "Betis": (base + "all/teams/244/schedule?fixture=true&lang=es&region=es", "244"),
    "España": (base + "all/teams/164/schedule?fixture=true&lang=es&region=es", "164"),
    "LaLiga": (base + f"esp.1/scoreboard?dates={today:%Y%m%d}-{end:%Y%m%d}&limit=100&lang=es&region=es", None),
}
def probe(item):
    name, (url, teamid) = item
    request = urllib.request.Request(url, headers={"Accept-Encoding": "identity", "User-Agent": "JARVIS-fixture-check/0.3"})
    try:
        with urllib.request.urlopen(request, timeout=15) as response:
            assert response.status == 200
            raw = response.read(1024*1024+1)
        assert len(raw) <= 1024*1024, "Response exceeds device read budget"
        data=json.loads(raw)
        events=data["events"]
        assert isinstance(events,list)
        sizes=[len(json.dumps(e,ensure_ascii=False,separators=(",",":")).encode()) for e in events]
        assert max(sizes,default=0)<32768, "An event exceeds streaming event limit"
        scheduled=0
        samples=[]
        for e in events:
            comp=e.get("competitions",[])
            if not comp: continue
            comp=comp[0]
            status=(comp.get("status") or e.get("status") or {}).get("type",{})
            if status.get("state")!="pre": continue
            sides=comp.get("competitors",[])
            if len(sides)!=2: continue
            assert {c.get("homeAway") for c in sides}=={"home","away"}
            if teamid:
                assert any((c.get("team") or {}).get("id",c.get("id"))==teamid for c in sides), "Wrong team"
            scheduled+=1
            if len(samples)<2:
                samples.append({"date":e.get("date"),"timeValid":e.get("timeValid",comp.get("timeValid")),"state":status.get("name"),"teams":[(c.get("team") or {}).get("displayName") for c in sides]})
        return {"target":name,"ok":True,"bytes":len(raw),"events":len(events),"scheduled":scheduled,"max_event_bytes":max(sizes,default=0),"sample":samples}
    except Exception as exc:
        return {"target":name,"ok":False,"error":str(exc)}

if __name__=="__main__":
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        results=list(pool.map(probe,targets.items()))
    output=Path("football-source-check.json")
    output.write_text(json.dumps(results,ensure_ascii=False,indent=2),encoding="utf-8")
    print(output.read_text(encoding="utf-8"))
    if not all(r["ok"] for r in results):
        raise SystemExit("One or more public fixture endpoints could not be verified")
