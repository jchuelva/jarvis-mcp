import asyncio, json, os, logging
from datetime import datetime, timedelta
from zoneinfo import ZoneInfo
from urllib.parse import urlparse
import httpx
import feedparser
import websockets

TZ=ZoneInfo("Europe/Madrid")
logging.basicConfig(level=logging.INFO)
logging.getLogger("websockets").setLevel(logging.WARNING)
TOOLS=[
 {"name":"tiempo_fuengirola","description":"Tiempo actual y previsión de tres días en Fuengirola, Málaga, España. Usar siempre para preguntas meteorológicas.","inputSchema":{"type":"object","properties":{}}},
 {"name":"noticias_espana","description":"Titulares recientes con fuente y fecha de Fuengirola, Málaga, Sevilla o España.","inputSchema":{"type":"object","properties":{"zona":{"type":"string","enum":["Fuengirola","Málaga","Sevilla","España"]}},"required":["zona"]}},
 {"name":"agenda_futbol","description":"Partidos, horarios españoles y resultados de LaLiga, Sevilla FC, Betis o selección española masculina. Cobertura según proveedor.","inputSchema":{"type":"object","properties":{"equipo":{"type":"string","enum":["LaLiga","Sevilla","Betis","España"]},"dias":{"type":"integer","minimum":1,"maximum":14}},"required":["equipo"]}}
]
async def get(client,url,**kwargs):
 r=await client.get(url,**kwargs); r.raise_for_status(); return r
async def weather(c):
 r=await get(c,"https://api.open-meteo.com/v1/forecast",params={"latitude":36.54,"longitude":-4.62,"current":"temperature_2m,apparent_temperature,precipitation,weather_code,wind_speed_10m","daily":"temperature_2m_max,temperature_2m_min,precipitation_probability_max,weather_code","timezone":"Europe/Madrid","forecast_days":3})
 return {"fuente":"Open-Meteo","lugar":"Fuengirola","datos":r.json()}
async def news(c,zona):
 q=zona if zona!="España" else "actualidad España"
 r=await get(c,"https://news.google.com/rss/search",params={"q":q+" when:2d","hl":"es","gl":"ES","ceid":"ES:es"})
 f=feedparser.parse(r.content)
 return {"zona":zona,"fuente":"Google News RSS; titulares, no artículos completos","titulares":[{"titulo":e.get("title"),"fecha":e.get("published"),"medio":e.get("source",{}).get("title"),"url":e.get("link")} for e in f.entries[:8]]}
async def football(c,equipo,dias=7):
 token=os.getenv("FOOTBALL_DATA_TOKEN")
 if not token: return {"error":"Falta configurar FOOTBALL_DATA_TOKEN; no inventar partidos."}
 today=datetime.now(TZ).date()
 end=today+timedelta(days=min(14,max(1,int(dias))))
 base="https://api.football-data.org/v4/"
 path={"LaLiga":"competitions/PD/matches","Sevilla":"teams/559/matches","Betis":"teams/90/matches","España":"teams/760/matches"}[equipo]
 r=await get(c,base+path,headers={"X-Auth-Token":token},params={"dateFrom":str(today-timedelta(days=1)),"dateTo":str(end)})
 matches=[]
 for m in r.json().get("matches",[]):
  matches.append({"local":m["homeTeam"]["name"],"visitante":m["awayTeam"]["name"],"hora":datetime.fromisoformat(m["utcDate"].replace("Z","+00:00")).astimezone(TZ).isoformat(),"estado":m["status"],"resultado":m.get("score",{}).get("fullTime"),"competicion":m.get("competition",{}).get("name")})
 return {"fuente":"football-data.org","equipo":equipo,"partidos":matches,"nota":"La ausencia de partidos puede deberse a cobertura limitada."}
async def dispatch(msg,c):
 if "id" not in msg: return None
 method=msg.get("method"); p=msg.get("params",{}); result=None
 if method=="initialize": result={"protocolVersion":p.get("protocolVersion","2024-11-05"),"capabilities":{"tools":{}},"serverInfo":{"name":"jarvis-mcp","version":"0.1.0"}}
 elif method=="ping": result={}
 elif method=="tools/list": result={"tools":TOOLS}
 elif method=="tools/call":
  try:
   name=p["name"]; args=p.get("arguments") or {}
   if name=="tiempo_fuengirola": data=await weather(c)
   elif name=="noticias_espana": data=await news(c,args["zona"])
   elif name=="agenda_futbol": data=await football(c,**args)
   else: raise ValueError("Herramienta desconocida")
   result={"content":[{"type":"text","text":json.dumps(data,ensure_ascii=False)}],"isError":"error" in data}
  except Exception:
   result={"content":[{"type":"text","text":"No se pudo consultar la fuente. No inventes datos."}],"isError":True}
 else: return {"jsonrpc":"2.0","id":msg["id"],"error":{"code":-32601,"message":"Method not found"}}
 return {"jsonrpc":"2.0","id":msg["id"],"result":result}
async def main():
 endpoint=os.environ["MCP_ENDPOINT"]
 u=urlparse(endpoint)
 if u.scheme!="wss" or u.hostname not in ("api.xiaozhi.me","api.tenclass.net"): raise ValueError("Endpoint XiaoZhi no permitido")
 delay=1
 async with httpx.AsyncClient(timeout=15,follow_redirects=True) as c:
  while True:
   try:
    async with websockets.connect(endpoint,ping_interval=20,ping_timeout=20) as ws:
     logging.info("MCP conectado"); delay=1
     async for raw in ws:
      msg=json.loads(raw)
      if isinstance(msg,dict):
       reply=await dispatch(msg,c)
       if reply is not None: await ws.send(json.dumps(reply,ensure_ascii=False))
   except Exception as e:
    logging.warning("Reconexión: %s",type(e).__name__)
   await asyncio.sleep(delay); delay=min(60,delay*2)
if __name__=="__main__": asyncio.run(main())
