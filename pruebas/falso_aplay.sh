#!/bin/sh
# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Simula aplay en las pruebas: consume el audio PCM (44100 Hz, 16 bits, estereo) a velocidad real.
exec python3 -c '
import sys, time
f = sys.stdin.buffer; seg = 176400 // 10; t = time.time()
while f.read(seg):
    t += 0.1; d = t - time.time()
    if d > 0: time.sleep(d)
'
