#!/usr/bin/env python3
"""Local install, never uploads key or IMDb CSV. Handles unsigned ESP32-S3 app image."""
import argparse, csv, functools, getpass, hashlib, json, operator, pathlib, re, struct, subprocess, sys, tempfile
from urllib.parse import urlencode
from urllib.request import urlopen
START=b'JARVIS_CFG_V15_START'.ljust(24,b'\0')
END=b'JARVIS_CFG_V15_END'.ljust(24,b'\0')
KEY_CAP,PROFILE_CAP=33,2049
SLOT=START+bytes(KEY_CAP+PROFILE_CAP)+END
SLOT_SIZE=len(SLOT)
MAX_APP=0x3f0000
HERE=pathlib.Path(__file__).resolve().parent
def layout(data,verify=True):
    if not 24<len(data)<=MAX_APP or data[0]!=0xe9 or data[23]!=1 or struct.unpack_from('<H',data,12)[0]!=9:
        raise ValueError('Imagen ESP32-S3 incompatible o sin hash.')
    if not 1<=data[1]<=16:raise ValueError('Numero de segmentos incompatible.')
    ranges=[];p=24;c=0xef
    for _ in range(data[1]):
        if p+8>len(data):raise ValueError('Cabecera de segmento incompleta.')
        _,n=struct.unpack_from('<II',data,p);p+=8
        if n>len(data)-p:raise ValueError('Segmento fuera de imagen.')
        ranges.append((p,p+n));c=functools.reduce(operator.xor,data[p:p+n],c);p+=n
    pos=p|15
    if len(data)!=pos+33 or any(data[p:pos]):raise ValueError('Pie de imagen no compatible; no se cambia.')
    if verify and (data[pos]!=c or data[pos+1:]!=hashlib.sha256(data[:pos+1]).digest()):
        raise ValueError('Checksum interno/sha ESP32 incorrectos.')
    return ranges,pos,c
def utf8_bound(s,n):
    b=s.encode('utf-8')
    return b[:n].decode('utf-8','ignore').encode('utf-8')
def validate_key(key):
    if not re.fullmatch(r'[A-Za-z0-9]{1,32}',key):raise ValueError('Formato de clave invalido.')
def patch(data,key,profile):
    ranges,pos,_=layout(data)
    if data.count(SLOT)!=1:raise ValueError('Zona de configuracion vacia no encontrada una sola vez.')
    start=data.index(SLOT);last=start+SLOT_SIZE
    if not any(a<=start and last<=b for a,b in ranges):raise ValueError('Zona fuera de segmento.')
    if key:validate_key(key)
    kb=key.encode('ascii').ljust(KEY_CAP,b'\0')
    pb=utf8_bound(profile,PROFILE_CAP-1).ljust(PROFILE_CAP,b'\0')
    if b'\0' in profile.encode('utf-8'):raise ValueError('Perfil contiene caracteres invalidos.')
    changed=bytearray(data)
    changed[start:last]=START+kb+pb+END
    _,check,c=layout(changed,False)
    assert check==pos
    changed[pos]=c;changed[pos+1:]=hashlib.sha256(changed[:pos+1]).digest()
    layout(bytes(changed))
    assert changed[:start]==data[:start] and changed[last:pos]==data[last:pos]
    return bytes(changed)
def profile_from_csv(csv_path):
    with open(csv_path,newline='',encoding='utf-8-sig') as f:
        reader=csv.DictReader(f)
        if not {'Title','User Rating'}.issubset(reader.fieldnames or []):raise ValueError('CSV no parece una exportacion de Tus valoraciones de IMDb.')
        rows=[]
        for r in reader:
            try:score=int(r['User Rating'])
            except (TypeError,ValueError):continue
            if not 1<=score<=10:continue
            title=' '.join((r['Title'] or '').split())[:100]
            if not title:continue
            year=''.join(c for c in (r.get('Year') or '') if c.isdigit())[:4]
            genres=[g.strip() for g in (r.get('Genres') or '').split(',') if g.strip()]
            rows.append((score,title,year,genres))
    if not rows:return ''
    # Mean rating only for genres with at least two rated titles.
    genres={}
    for score,_,_,gs in rows:
        for g in gs: genres.setdefault(g,[]).append(score)
    ranked=sorted(((sum(v)/len(v),len(v),g) for g,v in genres.items() if len(v)>=2),reverse=True)
    out=[f'Resumen de {len(rows)} valoraciones PERSONALES importadas de IMDb; no es historial completo.']
    if ranked:out.append('Generos mejor valorados: '+', '.join(f'{g} {avg:.1f}/10 ({n})' for avg,n,g in ranked[:5]))
    good=sorted((r for r in rows if r[0]>=8),key=lambda v:-v[0])[:10]
    bad=sorted((r for r in rows if r[0]<=4),key=lambda v:v[0])[:5]
    for label,group in [('Preferidas',good),('Menos gustadas',bad)]:
        if group:out.append(label+': '+'; '.join(f'{t} ({y}) {score}/10' for score,t,y,_ in group))
    return '\n'.join(out)
def verify_key_online(key):
    # The only recipient of the API key is OMDb via HTTPS. Avoid exception text
    # because URLs can include the key. Never send it to GitHub or the chat.
    try:
        url='https://www.omdbapi.com/?'+urlencode({'apikey':key,'i':'tt0133093','r':'json'})
        with urlopen(url,timeout=12) as response:
            d=json.loads(response.read(24001))
        return d.get('Response')=='True' and d.get('imdbID')=='tt0133093'
    except Exception:return False
def esptool(port,*args,capture=False):
    return subprocess.run([sys.executable,'-m','esptool','--port',port,*map(str,args)],check=True,text=True,capture_output=capture)
def verify_partition(backup,actual):
    if len(backup)!=0x1000000 or len(actual)!=4096 or backup[0x8000:0x9000]!=actual:raise ValueError('Copia de seguridad o tabla de particiones incompatibles.')
    es=[struct.unpack_from('<HBBII16sI',actual,i) for i in range(0,len(actual),32)]
    if not any(e[0]==0x50aa and e[1]==0 and e[2]==16 and e[3]==0x20000 and e[4]==MAX_APP and e[5].rstrip(b'\0')==b'ota_0' for e in es):
        raise ValueError('Particion ota_0 incorrecta.')
def recover_slot(data):
    # Old V0.15 seed lives at the already-verified fixed flash offset.
    # Return only locally; do not print or transmit its contents.
    if len(data)!=SLOT_SIZE or not data.startswith(START) or not data.endswith(END):
        return '', ''
    try:
        key=data[24:24+KEY_CAP].split(b'\0',1)[0].decode('ascii')
        profile=data[24+KEY_CAP:24+KEY_CAP+PROFILE_CAP].split(b'\0',1)[0].decode('utf-8')
        if key:validate_key(key)
        return key,profile
    except (ValueError,UnicodeError):
        return '', ''
def install(port,configure=False):
    app=HERE/'jarvis_v0_15_1_app.bin';backup=pathlib.Path(r'C:\BALL\firmware_backup.bin')
    b=app.read_bytes();expected=(HERE/'SHA256.txt').read_text(encoding='ascii').split()[0]
    if hashlib.sha256(b).hexdigest()!=expected:raise ValueError('SHA256 del firmware incorrecto.')
    layout(b)
    if not backup.is_file() or backup.stat().st_size!=0x1000000:raise ValueError('Falta la copia de seguridad completa C:\\BALL\\firmware_backup.bin.')
    print('JARVIS v0.15.1 - Cesped Company - correccion MCP')
    key='';profile=''
    if configure:
        print('Solo necesitas configurar OMDb si la clave no estaba guardada.')
        # Accept the key itself or the exact OMDb email header copied locally.
        raw=getpass.getpass('Clave OMDb (no se muestra): ').strip()
        match=re.fullmatch(r'(?i)Here is your key:\s*([A-Za-z0-9]{1,32})',raw)
        key=match.group(1) if match else raw
        if key:
            validate_key(key)
            print('Validando la clave directamente con OMDb...')
            if not verify_key_online(key):
                raise ValueError('OMDb no confirma la clave o no hay conexion. No se ha escrito el robot.')
            print('Clave OMDb validada.')
        taste=HERE/'MIS_GUSTOS.txt'
        if taste.is_file():profile=taste.read_text(encoding='utf-8-sig').strip()
        csvpath=HERE/'ratings.csv'
        if csvpath.is_file():
            imported=profile_from_csv(csvpath)
            if imported:profile=imported+('\n'+profile if profile else '')
            print('Preferencias de IMDb importadas localmente (resumen).')
    else:
        print('Actualizacion sin volver a pedir clave ni datos. Se conserva NVS.')
    print('Firmware verificado. Solo se escribira 0x20000. Wi-Fi y datos NVS se conservan.')
    if input('Conectar JARVIS en '+port+' e instalar? [S/N] ').strip().lower()!='s':
        print('Cancelado.');return
    with tempfile.TemporaryDirectory(prefix='jarvis_local_') as tmp:
        tmp=pathlib.Path(tmp)
        part=tmp/'partition.bin'
        sec=esptool(port,'get-security-info',capture=True).stdout
        if not re.search(r'Secure Boot:\s*Disabled',sec) or not re.search(r'Flash Encryption:\s*Disabled',sec):
            raise ValueError('Seguridad de la placa diferente de la comprobada. No se escribe.')
        esptool(port,'read-flash','0x8000','0x1000',part)
        verify_partition(backup.read_bytes(),part.read_bytes())
        # Recover an original V0.15 seed if this board still has it, so even
        # a key that failed to persist can be carried to the correction.
        old=tmp/'previous_config.bin'
        esptool(port,'read-flash','0x131d70',str(SLOT_SIZE),old)
        oldkey,oldprofile=recover_slot(old.read_bytes())
        updated=patch(b,key or oldkey,profile or oldprofile)
        print('Configuracion anterior conservada localmente cuando se encontraba en la imagen.')
        target=tmp/'jarvis_local.bin'
        target.write_bytes(updated)
        # Use the flash-image header integrity check above; esptool verifies the write.
        esptool(port,'--baud','460800','write-flash','0x20000',target)
    print('Instalacion completada. Pregunta: Yarvis, esta configurado OMDb?')
    print('Si NVS no confirma la clave persistente, no la des por guardada.')
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--port',default='COM3')
    parser.add_argument('--check-image',type=pathlib.Path,help='CI: confirma ranura y recalculo de hash con datos ficticios. No escribe hardware.')
    parser.add_argument('--configurar',action='store_true',help='Solo si falta la clave o se quiere importar otro perfil.')
    a=parser.parse_args()
    if a.check_image:
        data=a.check_image.read_bytes()
        patched=patch(data,'TEST0000','Perfil ficticio de prueba.')
        assert b'TEST0000\x00' in patched
        assert b'Perfil ficticio de prueba.' in patched
        off=data.index(SLOT); assert recover_slot(patched[off:off+SLOT_SIZE])==('TEST0000','Perfil ficticio de prueba.')
        print('Ranura reservada, parche de prueba y hash ESP32: OK.')
        return
    install(a.port,a.configurar)
if __name__=='__main__':
    try:main()
    except Exception as e:
        print('ERROR:',str(e) if isinstance(e,ValueError) else 'Instalacion interrumpida. Revisa conexion y archivos.')
        sys.exit(1)
