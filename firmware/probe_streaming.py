from datetime import datetime, timedelta, timezone
from pathlib import Path
from urllib.request import Request, urlopen
from zoneinfo import ZoneInfo
import json
BASE='https://raw.githubusercontent.com/jchuelva/jarvis-mcp/main/data/'
NOW=datetime.now(timezone.utc)
result={}
for label,file,source in [('series','streaming-premieres.json','TVmaze web episode schedule'),('films','streaming-films.json','Decine21 - Estrenos Películas')]:
    try:
        url=BASE+file
        with urlopen(Request(url,headers={'Accept':'application/json'}),timeout=15) as r:raw=r.read(24001)
        assert len(raw)<24000
        d=json.loads(raw);assert d['schema']==1 and d['source']==source and isinstance(d['events'],list)
        assert NOW.timestamp()-18*3600<=d['generated_at']<=NOW.timestamp()+300
        monday=NOW.astimezone(ZoneInfo('Europe/Madrid')).date();monday-=timedelta(days=monday.weekday())
        assert d['from']<=monday.isoformat() and d['through']>=(monday+timedelta(days=6)).isoformat()
        if label=='series':assert d['complete_days']==14
        else:assert set(d['coverage'])=={'Netflix','HBO Max','Prime Video','Disney+','Apple TV+'}
        result[label]={'ok':True,'count':len(d['events']),'bytes':len(raw),'from':d['from'],'through':d['through'],'source':source}
    except Exception as e:result[label]={'ok':False,'error':str(e)}
try:
    with urlopen('https://api.tvmaze.com/singlesearch/shows?q=The%20Office',timeout=15) as r:d=json.load(r)
    assert isinstance(d['id'],int) and d['name']
    result['series_lookup']={'ok':True,'id':d['id'],'title':d['name']}
except Exception as e:result['series_lookup']={'ok':False,'error':str(e)}
Path('streaming-source-check.json').write_text(json.dumps(result,ensure_ascii=False,indent=2));print(json.dumps(result,ensure_ascii=False))
