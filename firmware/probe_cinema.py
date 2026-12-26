import json, urllib.request, urllib.parse
from pathlib import Path
base="https://api.imdbapi.dev"
report={}
def check(key, path, field):
    try:
        req=urllib.request.Request(base+path,headers={"User-Agent":"JARVIS-source-check/0.10","Accept":"application/json"})
        with urllib.request.urlopen(req,timeout=12) as res:
            data=json.load(res)
        arr=data.get(field,[])
        report[key]={"ok":isinstance(arr,list) and bool(arr),"keys":list(data),"count":len(arr) if isinstance(arr,list) else None,"first":arr[0] if isinstance(arr,list) and arr else None}
    except Exception as e:
        report[key]={"ok":False,"error":str(e)}
check("search","/search/titles?query="+urllib.parse.quote("2001 A Space Odyssey"),"titles")
check("cast","/titles/tt0062622/credits","credits")
check("filmography","/names/nm0000199/filmography","filmography")
Path("cinema-source-check.json").write_text(json.dumps(report,indent=2,ensure_ascii=False))
print(json.dumps(report,ensure_ascii=False)[:5500])
