"""El motorunu gerçek fotoğraflarla dener. pip install ai-edge-litert opencv-python-headless
derle: g++ -std=c++17 -O2 -shared -fPIC testler/el_kopru.cpp cekirdek/el.cpp -o /tmp/libel.so"""
import ctypes as C
import cv2, numpy as np
from ai_edge_litert.interpreter import Interpreter
K = [(0,1),(1,2),(2,3),(3,4),(0,5),(5,6),(6,7),(7,8),(5,9),(9,10),(10,11),(11,12),(9,13),(13,14),(14,15),(15,16),(13,17),(17,18),(18,19),(19,20),(0,17)]
class Motor:
    def __init__(s, eklem="tam", so="/tmp/libel.so"):
        s.l = C.CDLL(so); s.l.el_sifirla(); s.t = 10**9
        s.m = [Interpreter(f"varliklar/{f}.tflite", num_threads=1) for f in ("avuc", f"eklem_{eklem}")]
        for m in s.m: m.allocate_tensors()
        s.g = np.zeros(224*224*3, np.float32); s.say = [0, 0]
    def kare(s, bgr, odak=None, cevir=0, dt=1/30):
        h, w = bgr.shape[:2]; h &= ~1; w &= ~1; bgr = bgr[:h, :w]
        i = np.ascontiguousarray(cv2.cvtColor(bgr, cv2.COLOR_BGR2YUV_I420)).ravel()
        y, u, v = np.split(i, [w*h, w*h*5//4]); s.t += int(dt*1e9)
        p = lambda a: a.ctypes.data_as(C.c_void_p)
        s.l.el_kare(p(y), p(u), p(v), w, h, cevir, C.c_float(odak or w*.75), C.c_int64(s.t))
        while (k := s.l.el_is(p(s.g))) >= 0:
            m = s.m[k]; n = (192, 224)[k]; s.say[k] += 1
            m.set_tensor(m.get_input_details()[0]["index"], s.g[:n*n*3].reshape(1, n, n, 3)); m.invoke()
            o = [m.get_tensor(d["index"]).copy() for d in m.get_output_details()] + [np.zeros(1, np.float32)]*2
            s.l.el_sonuc(*[p(a) for a in o[:4]])
        r = []
        a = np.zeros(109, np.float32)
        while s.l.el_al(len(r), p(a)): r.append((a[:105].reshape(21, 5).copy(), *a[105:].tolist()))
        return r
def ciz(im, eller):
    im = im.copy()
    for e, sag, guv, tut, tutuyor in eller:
        q = e[:, :2].astype(int); r = (90, 220, 90) if sag else (60, 160, 255); b = max(2, im.shape[1]//200)
        for a, c in K: cv2.line(im, tuple(q[a].tolist()), tuple(q[c].tolist()), r, b, cv2.LINE_AA)
        for c in q: cv2.circle(im, tuple(c.tolist()), b+1, (255, 255, 255), -1, cv2.LINE_AA)
        cv2.putText(im, f"{'sag' if sag else 'sol'} {-e[9,4]*100:.0f}cm t{tut:.1f}{' TUT' if tutuyor else ''}", (5, 24), 0, .7, (0, 0, 0), 4); cv2.putText(im, f"{'sag' if sag else 'sol'} {-e[9,4]*100:.0f}cm t{tut:.1f}{' TUT' if tutuyor else ''}", (5, 24), 0, .7, r, 2)
    return im
