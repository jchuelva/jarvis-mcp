"""Public and non-personal endpoint probes, before the firmware build."""
import json
from urllib.request import Request, urlopen
from urllib.error import HTTPError, URLError
from urllib.parse import urlencode
from pathlib import Path
import xml.etree.ElementTree as ET
UA="CespedCompany-JARVIS/0.17 (https://github.com/jchuelva/jarvis-mcp)"
def fetch(url, params, cap):
    req=Request(url+"?"+urlencode(params),headers={"User-Agent":UA,"Accept-Encoding":"identity"})
    with urlopen(req, timeout=5) as res:
        data=res.read(cap+1)
    if len(data)>cap: raise ValueError("response too large")
    return data
def action(params,cap):
    d=json.loads(fetch("https://www.wikidata.org/w/api.php",params,cap))
    if "error" in d:
        error=d["error"]
        raise ValueError("API error code: "+str(error.get("code","unknown"))[:50])
    return d
def wiki():
    b=fetch("https://es.wikipedia.org/w/api.php",dict(action="query",generator="search",gsrsearch="Miguel de Cervantes",gsrnamespace=0,gsrlimit=2,prop="extracts|pageprops",ppprop="disambiguation|wikibase_item",exintro=1,explaintext=1,exchars=1800,exlimit=2,format="json",formatversion=2,maxlag=5),24000)
    assert any(p.get("extract") for p in json.loads(b)["query"]["pages"])
def wikidata(legacy=False):
    params=dict(action="wbsearchentities",search="España",language="es",uselang="es",type="item",limit=3,format="json")
    params.update(maxlag=5) if legacy else params.update(formatversion=2)
    d=action(params,20000)
    assert any(x.get("id")=="Q29" for x in d["search"]),"Q29 missing"
def claims(legacy=False):
    params=dict(action="wbgetclaims",entity="Q29",property="P36",format="json")
    params.update(maxlag=5) if legacy else params.update(formatversion=2)
    d=action(params,30000)
    assert any(x["mainsnak"].get("datavalue",{}).get("value",{}).get("id")=="Q2807" for x in d["claims"]["P36"]),"Q2807 missing"
def health():
    b=fetch("https://wsearch.nlm.nih.gov/ws/query",dict(db="healthTopicsSpanish",rettype="brief",retmax=2,tool="CespedCompanyJARVIS",term="acidez estomacal"),48000)
    root=ET.fromstring(b)
    assert any(d.attrib.get("url","").startswith(("https://medlineplus.gov/spanish/","https://www.medlineplus.gov/spanish/")) and d.find("content[@name='title']") is not None and any(x.attrib.get("name") in ("FullSummary","fullSummary","snippet") for x in d.findall("content")) for d in root.iter("document"))
results={}
for name,f in [("wiki",wiki),("wikidata_legacy",lambda:wikidata(True)),("claims_legacy",lambda:claims(True)),("wikidata",wikidata),("claims",claims),("health",health)]:
    try:
        f();results[name]={"ok":True}
    except Exception as e:
        results[name]={"ok":False,"error":str(e)[:160]}
Path("info-source-check.json").write_text(json.dumps(results,indent=2,ensure_ascii=False))
print(json.dumps(results,ensure_ascii=False))
