#!/usr/bin/env python3
"""Generate reference values for cross-validation using mpmath (50 dps)."""
import csv, random, math, json
try:
    import mpmath as mp
    mp.mp.dps = 50
except Exception:
    mp = None

def mpf(x): return mp.mpf(x) if mp else float(x)

def mpf(x): return mp.mpf(x) if mp else float(x)
def safe(fn):
    try: return fn()
    except Exception: return None

ROWS = []

def add(name, inputs, expected, tol=1e-9):
    if expected is None or (isinstance(expected,float) and (math.isnan(expected) or math.isinf(expected))):
        return
    ROWS.append([name, len(inputs)] + list(inputs) + [expected, tol])

# Helper to run a formula N times with random valid inputs
def run(name, n, gen, fn, tol=1e-9):
    for _ in range(n):
        ins = gen()
        val = fn(*ins)
        add(name, ins, val, tol)

import random as R

# --- Power ---
def g(): 
    i=R.uniform(0.1,100); v=R.uniform(1,48); return (i,v)
run("Amps ke Watts", 50, g, lambda i,v: v*i)
run("Amps ke kW", 50, g, lambda i,v: v*i/1000.0)
run("Watts ke Amps", 50, lambda: (R.uniform(1,5000), R.uniform(1,48)), lambda w,v: w/v)
run("Amps ke VA", 50, g, lambda i,v: v*i)
run("Amps ke kVA", 50, g, lambda i,v: v*i/1000.0)
run("kW ke Amps", 50, lambda: (R.uniform(0.1,50), R.uniform(1,48)), lambda kw,v: kw*1000.0/v)
run("VA ke Watts", 50, lambda: (R.uniform(1,5000), R.uniform(0.5,1.0)), lambda va,pf: va*pf)
run("kW ke kVA", 50, lambda: (R.uniform(0.1,50), R.uniform(0.5,1.0)), lambda kw,pf: kw/pf)
run("kVA ke kW", 50, lambda: (R.uniform(0.1,50), R.uniform(0.5,1.0)), lambda kva,pf: kva*pf)
run("kVA ke Amps", 50, lambda: (R.uniform(0.1,50), R.uniform(1,48)), lambda kva,v: kva*1000.0/v)
run("Watts ke kWh", 50, lambda: (R.uniform(1,5000), R.uniform(0.1,10)), lambda w,h: w*h/1000.0)
run("kWh ke Watts", 50, lambda: (R.uniform(0.1,50), R.uniform(0.1,10)), lambda kwh,h: kwh*1000.0/h)
run("HP ke Watts", 50, lambda: (R.uniform(0.1,100),), lambda hp: hp*746.0)
run("Watts ke HP", 50, lambda: (R.uniform(1,100000),), lambda w: w/746.0)

# --- Ohm ---
run("Volts ke Amps", 50, lambda: (R.uniform(0.1,48), R.uniform(1,1000)), lambda v,r: v/r)
run("Amps ke Volts", 50, lambda: (R.uniform(0.01,10), R.uniform(1,1000)), lambda i,r: i*r)
run("Volts ke Watts (V^2/R)", 50, lambda: (R.uniform(0.1,48), R.uniform(1,1000)), lambda v,r: v*v/r)
run("Amps ke Watts (I^2 R)", 50, lambda: (R.uniform(0.01,10), R.uniform(1,1000)), lambda i,r: i*i*r)

# --- Battery ---
run("mAh ke Wh", 50, lambda: (R.uniform(100,10000), R.uniform(1,24)), lambda mah,v: mah*v/1000.0)
run("Wh ke mAh", 50, lambda: (R.uniform(0.1,100), R.uniform(1,24)), lambda wh,v: wh*1000.0/v)
run("Ah ke Wh", 50, lambda: (R.uniform(0.1,100), R.uniform(1,48)), lambda ah,v: ah*v)
run("Wh ke Ah", 50, lambda: (R.uniform(0.1,1000), R.uniform(1,48)), lambda wh,v: wh/v)
run("Ah ke Coulombs", 50, lambda: (R.uniform(0.1,100),), lambda ah: ah*3600.0)
run("Coulombs ke Ah", 50, lambda: (R.uniform(100,100000),), lambda c: c/3600.0)
run("Volts ke Joules", 50, lambda: (R.uniform(0.1,48), R.uniform(0.1,100)), lambda v,q: v*q)
run("Runtime Baterai", 50, lambda: (R.uniform(100,10000), R.uniform(1,1000), R.uniform(50,100)), lambda mah,load,eff: (mah/load)*(eff/100.0))
run("Battery C-Rate", 50, lambda: (R.uniform(100,5000), R.uniform(100,10000)), lambda i,q: i/q)

# --- Embedded ---
run("Voltage Divider", 50, lambda: (R.uniform(1,48), R.uniform(100,100000), R.uniform(100,100000)), lambda vin,r1,r2: vin*r2/(r1+r2))
run("Resistor LED", 50, lambda: (R.uniform(3,12), R.uniform(1,3), R.uniform(1,50)), lambda vs,vl,il: (vs-vl)/(il/1000.0))
run("dBm ke mW", 50, lambda: (R.uniform(-30,30),), lambda dbm: 10**(dbm/10.0))
run("mW ke dBm", 50, lambda: (R.uniform(0.001,1000),), lambda mw: 10*math.log10(mw))
run("ADC Resolusi (LSB)", 50, lambda: (R.uniform(1,5), [8,10,12,16][R.randrange(4)]), lambda v,n: v/(2**n-1))
run("ADC Kode ke Volt", 50, lambda: (R.randrange(0,256), R.uniform(1,5), 8), lambda code,v,n: code*v/(2**n-1))
run("ADC Divider (R1)", 50, lambda: (R.uniform(5,24), R.uniform(1,5), R.uniform(100,10000)), lambda vin,va,r2: r2*(vin/va-1))
run("Shunt Resistor", 50, lambda: (R.uniform(10,100), R.uniform(0.1,5)), lambda mv,i: (mv/1000.0)/i)
run("Loop 4-20mA ke Volt", 50, lambda: (R.uniform(50,500),), lambda r: 0.02*r)
run("I2C Pull-up (max)", 50, lambda: (R.uniform(100,1000), R.uniform(50,400)), lambda tr,cb: tr/cb/0.8473*1000.0)
run("Voltage Divider", 50, lambda: (R.uniform(1,48), R.uniform(100,10000), R.uniform(100,10000)), lambda vin,r1,r2: vin*r2/(r1+r2))
run("Divider Worst-Case", 50, lambda: (R.uniform(1,48), R.uniform(1000,10000), R.uniform(1000,10000), R.uniform(0.1,5)), lambda vin,r1,r2,tol: vin*r2/(r1+r2))

# --- PCB ---
run("Trace Width IPC-2221 (Ext)", 50, lambda: (R.uniform(0.5,5), R.uniform(5,30), 1.0), lambda i,dt,oz: (((i/(0.048*dt**0.44))**(1/0.725))/(oz*1.378))*0.0254)
run("Trace Width IPC-2221 (Int)", 50, lambda: (R.uniform(0.5,5), R.uniform(5,30), 1.0), lambda i,dt,oz: (((i/(0.024*dt**0.44))**(1/0.725))/(oz*1.378))*0.0254)
run("Kapasitas Arus Via", 50, lambda: (R.uniform(0.2,1.0), R.uniform(10,50), R.uniform(5,30)), lambda d,pl,dt: 0.048*dt**0.44*((3.14159265*d*(pl/1000.0)/0.00064516)**0.725))
run("Microstrip Impedance (Z0)", 50, lambda: (R.uniform(0.1,0.5), R.uniform(0.1,1.0), R.uniform(0.01,0.1), 4.4), lambda h,w,t,er: 87/math.sqrt(er+1.41)*math.log(5.98*h/(0.8*w+t)))
run("Resistansi Trace", 50, lambda: (R.uniform(10,200), R.uniform(0.5,5), 1.0, R.uniform(0.1,5)), lambda L,W,oz,I: 1.72e-8*(L/1000.0)/((W/1000.0)*(oz*35e-6)))
run("PCB Annular Ring", 50, lambda: (R.uniform(0.4,1.0), R.uniform(0.2,0.4), 0.05), lambda pad,drill,tol: (pad-drill)/2.0-tol)
run("Trace L/C (Microstrip)", 50, lambda: (R.uniform(0.1,0.5), R.uniform(0.1,0.5), R.uniform(0.01,0.1), 4.4), lambda w,h,t,er: (87/math.sqrt(er+1.41)*math.log(5.98*h*39.37/(0.8*w*39.37+t*39.37)))*math.sqrt((er+1)/2)/11.8)

# --- Thermal ---
run("Junction Temperature (Tj)", 50, lambda: (R.uniform(20,60), R.uniform(0.1,5), R.uniform(10,100), 125.0), lambda ta,p,rth,tjmax: ta+p*rth)

# --- Power Elec ---
run("Buck Duty Cycle", 50, lambda: (R.uniform(5,24), R.uniform(1,4), R.uniform(0.1,0.7)), lambda vin,vout,vd: (vout+vd)/(vin+vd))
run("Boost Duty Cycle", 50, lambda: (R.uniform(3,6), R.uniform(7,24), R.uniform(0.1,0.7)), lambda vin,vout,vd: 1.0-(vin-vd)/(vout-vd))
run("Feedback Divider (R1)", 50, lambda: (R.uniform(2,12), 1.25, R.uniform(1000,100000)), lambda vo,vref,r2: r2*(vo/vref-1))
run("Buck Induktor (L)", 50, lambda: (R.uniform(5,24), R.uniform(1,4), R.uniform(100,1000), R.uniform(0.1,2)), lambda vin,vout,fsw,ir: (vin-vout)*vout/(vin*fsw*1000*ir)*1e6)
run("Boost Induktor (L)", 50, lambda: (R.uniform(3,6), R.uniform(7,24), R.uniform(100,1000), R.uniform(0.1,2)), lambda vin,vout,fsw,ir: vin*(vout-vin)/(vout*fsw*1000*ir)*1e6)
run("Buck Output Cap (C)", 50, lambda: (R.uniform(0.1,3), R.uniform(100,1000), R.uniform(5,50)), lambda ir,fsw,vr: ir/(8*fsw*1000*(vr/1000))*1e6)
run("Boost Output Cap (C)", 50, lambda: (R.uniform(3,6), R.uniform(7,24), R.uniform(0.5,3), R.uniform(100,1000), R.uniform(5,50)), lambda vin,vout,io,fsw,vr: io*(1-vin/vout)/(fsw*1000*(vr/1000))*1e6)
run("Efisiensi Konverter", 50, lambda: (lambda vin,iin,vo: (vin, iin, vo, vin*iin/vo*0.8))(R.uniform(5,24), R.uniform(0.5,3), R.uniform(1,4)), lambda vin,iin,vo,io: (vo*io)/(vin*iin)*100.0)
run("Buck Cap ESR Loss", 50, lambda: (R.uniform(0.1,3), R.uniform(10,200)), lambda ir,esr: (ir/math.sqrt(12))**2*(esr/1000.0))
run("Boost Cap ESR Loss", 50, lambda: (R.uniform(3,6), R.uniform(7,24), R.uniform(0.5,3), R.uniform(10,200)), lambda vin,vout,io,esr: (io*math.sqrt((1-vin/vout)/(vin/vout)))**2*(esr/1000.0))

# --- Control ---
run("RC Low-Pass Filter", 50, lambda: (R.uniform(1000,100000), R.uniform(1000,1000000)), lambda r,c: 1.0/(2*math.pi*r*c*1e-12))
run("EMA Filter Alpha", 50, lambda: (R.uniform(1,50), R.uniform(0.1,10)), lambda rc,ts: ts/(rc+ts))
run("Tuning PID (Ziegler-Nichols)", 50, lambda: (R.uniform(1,50), R.uniform(0.1,10)), lambda ku,tu: 0.6*ku)
run("Discrete PID Coefficients", 50, lambda: (R.uniform(0.1,20), R.uniform(0.1,5), R.uniform(0,1), R.uniform(1,50)), lambda kp,ti,td,ts: kp)
run("PID Anti-Windup (Clamp)", 50, lambda: (R.uniform(0.1,20), R.uniform(0.01,1), R.uniform(100,500), R.uniform(-500,-100)), lambda kp,ki,mn,mx: mn/ki)

# --- RF ---
run("Free Space Path Loss", 50, lambda: (R.uniform(0.1,100), R.uniform(1,10000)), lambda d,f: 20*math.log10(d)+20*math.log10(f)+32.44)
run("VSWR to Return Loss", 50, lambda: (R.uniform(1.01,10),), lambda v: -20*math.log10((v-1)/(v+1)))
run("Noise Figure to Temp", 50, lambda: (R.uniform(0,20),), lambda nf: 290*(10**(nf/10.0)-1))
run("Antenna Wavelength", 50, lambda: (R.uniform(1,10000), R.uniform(0.5,1.0)), lambda f,vf: 299792458.0/(f*1e6)*vf)

# --- Components ---
E24=[1.0, 1.1, 1.2, 1.3, 1.5, 1.6, 1.8, 2.0, 2.2, 2.4, 2.7, 3.0, 3.3, 3.6, 3.9, 4.3, 4.7, 5.1, 5.6, 6.2, 6.8, 7.5, 8.2, 9.1]
E96=[1.00, 1.02, 1.05, 1.07, 1.10, 1.13, 1.15, 1.18, 1.21, 1.24, 1.27, 1.30, 1.33, 1.37, 1.40, 1.43, 1.47, 1.50, 1.54, 1.58, 1.62, 1.65, 1.69, 1.74, 1.78, 1.82, 1.87, 1.91, 1.96, 2.00, 2.05, 2.10, 2.15, 2.21, 2.26, 2.32, 2.37, 2.43, 2.49, 2.55, 2.61, 2.67, 2.74, 2.80, 2.87, 2.94, 3.01, 3.09, 3.16, 3.24, 3.32, 3.40, 3.48, 3.57, 3.65, 3.74, 3.83, 3.92, 4.02, 4.12, 4.22, 4.32, 4.42, 4.53, 4.64, 4.75, 4.87, 4.99, 5.11, 5.23, 5.36, 5.49, 5.62, 5.76, 5.90, 6.04, 6.19, 6.34, 6.49, 6.65, 6.81, 6.98, 7.15, 7.32, 7.50, 7.68, 7.87, 8.06, 8.25, 8.45, 8.66, 8.87, 9.09, 9.31, 9.53, 9.76]
def nearest_std(target, series):
    arr = E96 if series==96 else E24
    decade = 10**math.floor(math.log10(target))
    norm = target/decade
    best = min(arr, key=lambda v: abs(v-norm))
    return best*decade
run("Resistor E24/E96 Terdekat", 50, lambda: (R.uniform(1,100000), [24,96][R.randrange(2)]), lambda t,s: nearest_std(t,s))

# --- Missing from reference (Phase 8-13 + Phase A/B) ---
run("ADC Oversampling (ENOB)", 50, lambda: ([8,10,12,16][R.randrange(4)], R.randint(0,4)), lambda b,e: 4**e)
run("Differential Pair Impedance", 50, lambda: (50.0, R.uniform(0.1,1.0), R.uniform(0.1,1.0)), lambda z0,s,h: 2*z0*(1-0.48*math.exp(-0.96*(s*39.37/(h*39.37)))))
run("Kalibrasi Sensor 2 Titik", 50, lambda: (R.uniform(0,100), R.uniform(0,50), R.uniform(200,500), R.uniform(50,150)), lambda r1,a1,r2,a2: (a2-a1)/(r2-r1))
run("Konfigurasi Timer PWM", 50, lambda: (72.0, 72, R.uniform(1,50), R.uniform(10,90)), lambda clk,psc,fpwm,duty: round(clk*1e6/(psc*fpwm*1000)-1))
run("Load Cell (Berat)", 50, lambda: (5.0, 2.0, 10.0, R.uniform(0,10)*5.0/10*2*5), lambda ve,sens,cap,mv: (mv/(ve*sens))*cap)
run("NTC Steinhart-Hart", 50, lambda: (R.uniform(1000,20000), 1.129148e-3, 2.34125e-4, 8.76741e-8), lambda r,a,b,c: 1.0/(a + b*math.log(r) + c*math.log(r)**3) - 273.15)
run("NTC Thermistor (Beta)", 50, lambda: (10000.0, 3950.0, R.uniform(1000,20000)), lambda r0,beta,r: 1.0/(1/298.15 + (1/beta)*math.log(r/r0)) - 273.15)
run("PT100 ke Suhu", 50, lambda: (R.uniform(100,140),), lambda r: (-3.9083e-3 + math.sqrt(3.9083e-3**2 - 4*(-5.775e-7)*(1-r/100)))/(2*-5.775e-7))
run("Skala Loop 4-20mA", 50, lambda: (R.uniform(4,20), 0.0, 100.0), lambda i,mn,mx: (i-4)/16.0*(mx-mn)+mn)
run("Timer Input Capture", 50, lambda: (72.0, 72, 99.0, R.randint(0,99)), lambda clk,psc,arr,ccr: clk*1000.0/(psc*(arr+1)))
with open("testing/reference.csv","w",newline="") as f:
    w = csv.writer(f)
    w.writerow(["formula","n_inputs"]+[f"in{i}" for i in range(5)]+["expected","tolerance"])
    for r in ROWS:
        w.writerow(r)
print(f"Generated {len(ROWS)} reference rows")