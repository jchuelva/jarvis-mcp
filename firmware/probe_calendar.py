import json,time,urllib.request
from pathlib import Path
url="https://raw.githubusercontent.com/jchuelva/jarvis-mcp/main/data/laliga.json"
out={"url":url}
try:
    with urllib.request.urlopen(urllib.request.Request(url,headers={"Accept-Encoding":"identity","User-Agent":"JARVIS-calendar-check/0.12"}),timeout=15) as r:
        raw=r.read(100001)
    assert len(raw)<100001
    d=json.loads(raw)
    assert d["schema"]==1 and d["complete"] is True and len(d["teams"])==20
    assert -300 <= time.time()-d["generated_at"] < 43200
    events=d["events"];assert len(events)>0
    out.update(ok=True,teams=len(d["teams"]),events=len(events),bytes=len(raw),first=events[0]["date"])
except Exception as e:
    out.update(ok=False,error=str(e))
Path("calendar-source-check.json").write_text(json.dumps(out,indent=2))
print(out)
