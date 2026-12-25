"""Validate the same public endpoints used on device; reports have no credentials."""
from datetime import datetime
from zoneinfo import ZoneInfo
from urllib.request import Request, urlopen
from pathlib import Path
import json, decimal

now=datetime.now(ZoneInfo("Europe/Madrid"))
year=now.year
league_year=year-(now.month<7)
report={"checked_at":now.isoformat(),"sources":{}}
def check(name,url,validate):
    result={"url":url}
    try:
        with urlopen(Request(url,headers={"Accept":"application/json","Accept-Encoding":"identity","User-Agent":"JARVIS-source-check/0.7"}),timeout=15) as r:
            result["http"]=r.status
            data=json.load(r)
        result.update(validate(data))
        result["ok"]=True
    except Exception as e:
        result.update(ok=False,error=str(e))
    report["sources"][name]=result
    print(name, result, flush=True)
def league(d):
    assert d["season"]["year"]==league_year,"Wrong or missing season"
    entries=d["children"][0]["standings"]["entries"]
    assert len(entries)==20,"Expected all 20 teams"
    ids=set(); ranks=[]; points=[]
    for e in entries:
        team=e["team"]
        assert team["id"] not in ids and team["displayName"]
        ids.add(team["id"])
        stats={s["name"]:s.get("value",s.get("displayValue")) for s in e["stats"]}
        rank=stats.get("rank",e.get("rank",stats.get("position")))
        ranks.append(int(rank) if rank is not None else None)
        points.append(decimal.Decimal(str(stats["points"])))
    assert all(p.is_finite() for p in points)
    if all(r is None for r in ranks):
        assert points==sorted(points,reverse=True),"No explicit rank and table is not ordered by points"
    else:
        assert sorted(ranks)==list(range(1,21))
    assert {"243","244"}<=ids
    return {"season":league_year,"rows":len(entries),"rank_source":"ordered table" if ranks[0] is None else "published rank"}
def standings(d,teams):
    t=d["MRData"]["StandingsTable"];assert int(t["season"])==year
    lists=t["StandingsLists"];assert lists,"No standings for current F1 season"
    rows=lists[0]["ConstructorStandings" if teams else "DriverStandings"]
    assert rows
    ids=set()
    for row in rows:
        a=row["Constructor" if teams else "Driver"];i=a["constructorId" if teams else "driverId"]
        assert i not in ids and int(row["position"])>0 and decimal.Decimal(row["points"]).is_finite()
        ids.add(i)
    assert int(d["MRData"]["total"])==len(rows)
    return {"season":year,"rows":len(rows)}
def races(d,y):
    t=d["MRData"]["RaceTable"];assert int(t["season"])==y
    rows=t["Races"];assert rows,"Calendar not yet published"
    assert int(d["MRData"]["total"])==len(rows)
    for i,r in enumerate(rows,1):
        assert int(r["round"])==i and int(r["season"])==y
        datetime.fromisoformat(r["date"]+"T"+r.get("time","12:00:00Z"))
    return {"season":y,"rows":len(rows),"first":rows[0]["date"],"last":rows[-1]["date"]}
root="https://api.jolpi.ca/ergast/f1/"
check("laliga",f"https://site.api.espn.com/apis/v2/sports/soccer/esp.1/standings?season={league_year}",league)
check("f1_drivers",f"{root}{year}/driverstandings/?limit=100",lambda d:standings(d,False))
check("f1_constructors",f"{root}{year}/constructorstandings/?limit=100",lambda d:standings(d,True))
check("f1_calendar",f"{root}{year}/races/?limit=100",lambda d:races(d,year))
if now.month>=11: check("f1_next_calendar",f"{root}{year+1}/races/?limit=100",lambda d:races(d,year+1))
Path("sports-source-check.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
