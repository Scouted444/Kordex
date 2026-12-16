# Draws the Kordex emblem: a faceted orange "chord crystal" in a chrome ring, cut by a waveform.
import math, sys, cairocffi as cairo
def emblem(S, bg=None):
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, S, S); c = cairo.Context(surf)
    cx = cy = S/2; R = S*0.47
    if bg: c.set_source_rgb(*bg); c.paint()
    # drop shadow
    for i in range(12):
        c.arc(cx, cy + S*0.02, R - i*S*0.002, 0, 2*math.pi); c.set_source_rgba(0,0,0,0.035); c.fill()
    # chrome bezel
    g = cairo.LinearGradient(0, cy-R, 0, cy+R)
    for o,v in [(0,0.95),(0.35,0.62),(0.5,0.38),(0.65,0.70),(1,0.30)]: g.add_color_stop_rgb(o, v, v, v*1.04)
    c.arc(cx, cy, R, 0, 2*math.pi); c.set_source(g); c.fill()
    # dark inner well
    r2 = R*0.86
    g = cairo.RadialGradient(cx, cy - r2*0.3, r2*0.1, cx, cy, r2)
    g.add_color_stop_rgb(0, 0.20, 0.21, 0.25); g.add_color_stop_rgb(1, 0.05, 0.05, 0.07)
    c.arc(cx, cy, r2, 0, 2*math.pi); c.set_source(g); c.fill()
    c.arc(cx, cy, r2, 0, 2*math.pi); c.set_line_width(S*0.008); c.set_source_rgba(0,0,0,0.6); c.stroke()
    # faceted crystal (hexagonal gem, tall)
    h = r2*0.78; w = r2*0.62
    top = (cx, cy-h); bot = (cx, cy+h*0.98)
    ul = (cx-w, cy-h*0.42); ur = (cx+w, cy-h*0.42); ll = (cx-w, cy+h*0.40); lr = (cx+w, cy+h*0.40)
    core = (cx - w*0.08, cy - h*0.05)
    facets = [
        ([top, ur, core], (1.00,0.78,0.35)), ([top, core, ul], (1.00,0.66,0.22)),
        ([ul, core, ll], (0.93,0.45,0.10)), ([ur, lr, core], (0.98,0.56,0.14)),
        ([ll, core, bot], (0.72,0.27,0.05)), ([core, lr, bot], (0.85,0.36,0.07)),
    ]
    for pts, col in facets:
        c.move_to(*pts[0]); [c.line_to(*p) for p in pts[1:]]; c.close_path()
        x0,y0 = pts[0]; g = cairo.LinearGradient(x0, y0, pts[2][0], pts[2][1])
        g.add_color_stop_rgb(0, min(1,col[0]*1.08), min(1,col[1]*1.1), min(1,col[2]*1.2)); g.add_color_stop_rgb(1, *[v*0.85 for v in col])
        c.set_source(g); c.fill_preserve(); c.set_line_width(S*0.004); c.set_source_rgba(1,0.9,0.7,0.35); c.stroke()
    # outline of the gem
    c.move_to(*top); [c.line_to(*p) for p in (ur, lr, bot, ll, ul)]; c.close_path()
    c.set_line_width(S*0.01); c.set_source_rgba(0.35,0.12,0.02,0.9); c.stroke()
    # waveform cut through the crystal (dark groove + bright line)
    def wave():
        n = 64; x0 = cx - r2*0.92; x1 = cx + r2*0.92
        for i in range(n+1):
            t = i/n; x = x0 + (x1-x0)*t
            env = math.sin(math.pi*t)**1.6
            y = cy + h*0.06 - math.sin(t*math.pi*5.0)*h*0.34*env
            (c.move_to if i == 0 else c.line_to)(x, y)
    c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_line_join(cairo.LINE_JOIN_ROUND)
    wave(); c.set_line_width(S*0.075); c.set_source_rgba(0.08,0.04,0.02,0.85); c.stroke()
    wave(); c.set_line_width(S*0.038); 
    g = cairo.LinearGradient(cx-r2, 0, cx+r2, 0)
    g.add_color_stop_rgb(0, 0.55,0.95,1.0); g.add_color_stop_rgb(0.5, 1,1,1); g.add_color_stop_rgb(1, 0.55,0.95,1.0)
    c.set_source(g); c.stroke()
    # glossy highlight over the top half
    c.save(); c.arc(cx, cy, r2, 0, 2*math.pi); c.clip()
    c.save(); c.translate(cx, cy - r2*0.55); c.scale(1.0, 0.55); c.arc(0, 0, r2*1.0, 0, 2*math.pi); c.restore()
    g = cairo.LinearGradient(0, cy - r2, 0, cy)
    g.add_color_stop_rgba(0, 1,1,1,0.42); g.add_color_stop_rgba(1, 1,1,1,0.02)
    c.set_source(g); c.fill(); c.restore()
    # bezel rim highlight
    c.arc(cx, cy, R - S*0.004, math.pi*1.1, math.pi*1.9); c.set_line_width(S*0.006); c.set_source_rgba(1,1,1,0.8); c.stroke()
    return surf
if __name__ == "__main__":
    S = int(sys.argv[2]) if len(sys.argv) > 2 else 512
    emblem(S).write_to_png(sys.argv[1])
