"""Original red optical lens graphic, generated for round 240px firmware UI.
No image downloads or dependencies. Output LVGL RGB565, three brightness states per battery colour.
"""
from math import hypot, exp, sin, cos, atan2, pi
from pathlib import Path
import struct, zlib, sys

SIZE=224
def pixel(x,y,state):
    colour, state=divmod(state,3)
    dx=(x-(SIZE-1)/2)*176/SIZE; dy=(y-(SIZE-1)/2)*176/SIZE
    r=hypot(dx,dy); a=atan2(dy,dx)
    gain=(0.69,1.0,1.16)[state]
    # Feathered black mounting edge, satin metal bevel, glass and optical rings.
    if r>=86: return (0,0,0)
    light=(cos(a+2.05)+1)*.5
    if r>=83:
        g=9+15*light
        g*=min(1,(86-r)/1.5)
        return (g,g,g*1.05)
    if r>=79:
        g=30+68*light+17*cos((r-79)*pi/4)
        return (g,g*1.015,g*1.03)
    if r>=75:
        g=17+12*light+7*sin(r*3)
        return (g,g,g*1.08)
    if r>=71:
        g=36+42*light
        return (g,g*.94,g*.93)
    if r>=67:
        g=7+10*light
        return (g,g*.92,g*.98)
    if r>=64:
        return (24+19*light,4+7*light,4+6*light)
    glow=exp(-(r/29)**2)
    core=exp(-(r/7.5)**2)
    halo=exp(-((r-19)/9.5)**2)
    ring=exp(-((r-57)/1.1)**2)+.4*exp(-((r-48)/1.7)**2)
    glass=exp(-((dx+16)/24)**2-((dy+24)/10)**2)
    red=(13+gain*(173*glow+38*halo+120*core)+27*ring+26*glass)
    green=(1.5+gain*(17*glow+205*core)+4*ring+9*glass)
    blue=(2+gain*(7*glow+44*core)+4*ring+10*glass)
    # Keep the exact original red pixels for normal operation.
    # Recolour only the illuminated interior, never the metal or black surround.
    if colour==1:  # orange, low battery
        green=max(green,red*.43)
        blue*=.7
    elif colour==2:  # yellow, critically low
        green=max(green,red*.87)
        blue*=.78
    return red,green,blue

def rgb(x,y,state):
    return tuple(max(0,min(255,round(v))) for v in pixel(x,y,state))

def bitmap(state):
    data=bytearray()
    for y in range(SIZE):
        for x in range(SIZE):
            r,g,b=rgb(x,y,state)
            value=(r>>3)<<11|(g>>2)<<5|(b>>3)
            data.extend(struct.pack('<H',value))
    return bytes(data)

def png(path,state=1):
    # 240px preview exactly sized to the robot's visible display.
    w=240; y0=(w-SIZE)//2; rows=[]
    for y in range(w):
        row=bytearray([0])
        for x in range(w):
            if y0<=x<y0+SIZE and y0<=y<y0+SIZE:
                row.extend(rgb(x-y0,y-y0,state))
            else: row.extend((0,0,0))
        rows.append(row)
    def chunk(name,data):
        return struct.pack('>I',len(data))+name+data+struct.pack('>I',zlib.crc32(name+data)&0xffffffff)
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,w,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(rows),9))+chunk(b'IEND',b''))

def generate(out):
    with out.open('w') as f:
        f.write('#pragma once\n#include <lvgl.h>\n#include <cstdint>\nnamespace jarvis_lens {\n')
        f.write(f'constexpr unsigned size={SIZE};\n')
        for state in range(9):
            data=bitmap(state)
            f.write(f'alignas(4) static const uint8_t lens_{state}[] = {{\n')
            for offset in range(0,len(data),32):
                f.write(','.join(f'0x{x:02x}' for x in data[offset:offset+32])+',\n')
            f.write('};\n')
        f.write("""inline lv_image_dsc_t descriptor(const uint8_t *pixels) {
    lv_image_dsc_t image{};
    image.header.magic=LV_IMAGE_HEADER_MAGIC;
    image.header.cf=LV_COLOR_FORMAT_RGB565;
    image.header.w=size;
    image.header.h=size;
    image.header.stride=size*2;
    image.data_size=size*size*2;
    image.data=pixels;
    return image;
}
inline const lv_image_dsc_t *image(int state) {
    static const lv_image_dsc_t frames[]={descriptor(lens_0),descriptor(lens_1),descriptor(lens_2),
        descriptor(lens_3),descriptor(lens_4),descriptor(lens_5),
        descriptor(lens_6),descriptor(lens_7),descriptor(lens_8)};
    return &frames[state >= 0 && state < 9 ? state : 0];
}
} // namespace jarvis_lens
""")

if __name__=='__main__':
    generate(Path(sys.argv[1]))
    if len(sys.argv)>2:
        target=Path(sys.argv[2])
        png(target)
        png(target.with_name('JARVIS_lente_naranja.png'),4)
        png(target.with_name('JARVIS_lente_amarilla.png'),7)
