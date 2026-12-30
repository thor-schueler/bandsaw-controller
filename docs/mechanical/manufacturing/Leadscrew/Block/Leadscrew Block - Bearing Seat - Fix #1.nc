(Leadscrew Block - Bearing Seat - Fix 1)
(T6 D=6.35 CR=0 - ZMIN=-7 - flat end mill)
G90 G94
G17
G21
(-Attention- Property Safe Retracts is set to Clearance Height.)
(Ensure the clearance height will clear the part and or fixtures.)
(Raise the Z-axis to a safe height before starting the program.)
(When using Fusion for Personal Use, the feedrate of rapid)
(moves is reduced to match the feedrate of cutting moves,)
(which can increase machining time. Unrestricted rapid moves)
(are available with a Fusion Subscription.)

(Finish Bearing Seat - Fix)
T6
S8000 M3
G17 G90 G94
G54
G0 X-0.635 Y-6.358
Z15
G1 Z2 F300
Z0.635
G19 G2 Y-6.992 Z0 J-0.635 K0
G1 Y-7.31
G17 G3 X0 Y-7.945 I0.635 J0
X0 Y7.945 Z-0.388 I0 J7.945
X0 Y-7.945 Z-0.777 I0 J-7.945
X0 Y7.945 Z-1.165 I0 J7.945
X0 Y-7.945 Z-1.553 I0 J-7.945
X0 Y7.945 Z-1.942 I0 J7.945
X0 Y-7.945 Z-2.33 I0 J-7.945
X0 Y7.945 Z-2.718 I0 J7.945
X0 Y-7.945 Z-3.107 I0 J-7.945
X0 Y7.945 Z-3.495 I0 J7.945
X0 Y-7.945 Z-3.883 I0 J-7.945
X0 Y7.945 Z-4.272 I0 J7.945
X0 Y-7.945 Z-4.66 I0 J-7.945
X0 Y7.945 Z-5.048 I0 J7.945
X0 Y-7.945 Z-5.436 I0 J-7.945
X0 Y7.945 Z-5.825 I0 J7.945
X0 Y-7.945 Z-6.213 I0 J-7.945
X0 Y7.945 Z-6.601 I0 J7.945
X-7.938 Y-0.33 Z-6.801 I0 J-7.945
X0.659 Y-7.918 Z-7 I7.938 J0.33
X-0.659 Y7.918 I-0.659 J7.918
X0.659 Y-7.918 I0.659 J-7.918
X1.239 Y-7.232 I-0.053 J0.633
G1 X1.212 Y-6.916
X1.204 Y-6.817 Z-6.992
X1.196 Y-6.72 Z-6.969
X1.189 Y-6.628 Z-6.931
X1.182 Y-6.544 Z-6.879
X1.175 Y-6.468 Z-6.814
X1.17 Y-6.404 Z-6.738
X1.166 Y-6.352 Z-6.653
X1.162 Y-6.314 Z-6.561
X1.161 Y-6.291 Z-6.464
X1.16 Y-6.283 Z-6.365
Z15

M5
M30
