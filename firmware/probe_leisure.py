import json
from urllib.request import Request,urlopen
from urllib.parse import urlencode
from pathlib import Path
result={}
def get(url):
    with urlopen(Request(url,headers={'User-Agent':'CespedCompany-JARVIS-Personal/0.15','Accept':'application/json'}),timeout=15) as r:
        raw=r.read(24001);assert len(raw)<24000
    return json.loads(raw)
try:
    d=get('https://geocoding-api.open-meteo.com/v1/search?'+urlencode({'name':'Fuengirola, España','count':5,'language':'es','format':'json'}))
    results=[x for x in d['results'] if x.get('name')=='Fuengirola']
    assert len(results)==1
    row=results[0]; lat,lon=row['latitude'],row['longitude']
    result['geocoding']={'ok':True,'name':row['name'],'country':row['country']}
    q=f'[out:json][timeout:5];(nwr(around:5000,{lat:.5f},{lon:.5f})["tourism"="museum"]["name"];);out tags 15;'
    try:
        o=get('https://overpass-api.de/api/interpreter?'+urlencode({'data':q}))
        assert not o.get('remark') and isinstance(o['elements'],list)
        names=[x['tags']['name'] for x in o['elements'] if x.get('tags',{}).get('name')]
        result['venues']={'ok':True,'count':len(names),'example':names[:2]}
    except Exception as e:result['venues']={'ok':False,'error':str(e)}
except Exception as e:result['geocoding']={'ok':False,'error':str(e)}
Path('leisure-source-check.json').write_text(json.dumps(result,ensure_ascii=False,indent=2));print(json.dumps(result,ensure_ascii=False))
