from urllib.request import Request,urlopen
import json,csv,io,datetime,collections
from zoneinfo import ZoneInfo
now=datetime.datetime.now(ZoneInfo("Europe/Madrid")); year=now.year-(now.month<7)
season=f"{year%100:02d}{(year+1)%100:02d}"
def read(url):
    with urlopen(Request(url,headers={"User-Agent":"JARVIS-data-probe/1.0","Accept-Encoding":"identity"}),timeout=15) as f:
        data=f.read(1024*1024+1); assert len(data)<=1024*1024; print("HTTP", f.status, "bytes",len(data),url,flush=True)
        return data
try:
    d=list(csv.DictReader(io.StringIO(read(f"https://www.football-data.co.uk/mmz4281/{season}/SP1.csv").decode("utf-8-sig"))))
    print("CSV columns",list(d[0]),"rows",len(d))
    print("CSV stats count",{k:sum(bool(x.get(k)) for x in d) for k in ["FTHG","FTAG","HC","AC","HF","AF","HS","AS","HST","AST","HY","AY","HR","AR"]})
    print("CSV names",sorted({x["HomeTeam"] for x in d}|{x["AwayTeam"] for x in d}))
    print("CSV last", {k:d[-1].get(k) for k in ["Date","HomeTeam","AwayTeam","FTHG","FTAG","HC","AC","HF","AF"]})
except Exception as e: print("CSV ERROR",str(e))
base="https://site.api.espn.com/apis/site/v2/sports/soccer/"
for u in [base+"esp.1/statistics", "https://site.web.api.espn.com/apis/site/v2/sports/soccer/esp.1/statistics",base+"esp.1/teams/243/schedule?season="+str(year),base+"all/teams/243/schedule?season="+str(year)]:
    try:
        d=json.loads(read(u)); print("ROOT KEYS",list(d),"season",d.get("season"))
        for k in ("stats","leaders","statistics","categories"):
            if k in d:
                print("LEADERS SCHEMA",k,json.dumps(d[k],ensure_ascii=False)[:9500])
        events=d.get("events",[])
        if events:
            completed=[e for e in events if (e.get("competitions") or [{}])[0].get("status",{}).get("type",{}).get("completed")]
            print("SCHED",len(events),len(completed))
            if completed:
                event=completed[-1]
                url=base+"esp.1/summary?event="+event["id"]
                try:
                    detail=json.loads(read(url))
                    print("SUMMARY ROOT",list(detail))
                    for key in ["rosters","boxscore","header","predictor"]:
                        item=detail.get(key)
                        if item:
                            print("SUMMARY",key,json.dumps(item,ensure_ascii=False)[:5500])
                except Exception as e: print("SUMMARY ERROR",str(e))
    except Exception as e: print("ESPN ERROR",str(e))

for p in ["esp.1/teams/243/statistics?season="+str(year),"esp.1/teams/243/roster?season="+str(year),"esp.1/teams/243/schedule?fixture=true","esp.1/teams/243/schedule?season="+str(year)+"&fixture=true"]:
    try:
        d=json.loads(read(base+p));print("ADDITIONAL",p,list(d),str(d.get("season")))
        for k in ["stats","statistics","athletes","events"]:
            if k in d:
                item=d[k]; print("ADDITIONAL_SCHEMA",k,json.dumps(item,ensure_ascii=False)[:6000])
    except Exception as e: print("ADDITIONAL_ERROR",p,str(e))
