import math,sys
sys.path.insert(0,'deps')
import numpy as np
for r in ['0.01','22']:
 a=np.loadtxt(r+'.dat')
 for i in [1,3]:
  y=a[:,i]; t=a[:,0]; print(r,i, 'overshoot %',round((y.max()-y[-1])/(y[-1]-y[0])*100,3),'last outside 2% us from start',round((t[abs(y-y[-1])>.0002][-1]-5e-6)*1e6,3))
R=9.98e6; r=100200; T=1/(1/R+1/r)*20e-9
trip=1.24*(R+r)/54900
print('tau',T,'nominal threshold',trip)
for start in [50,100,150,200,220]:
 t=0
 while start+25000*(t-T*(1-math.exp(-t/T)))<trip:t+=1e-7
 print(start,t*1000,start+25000*t,(start+25000*t)*0.6)
for load in [1e99,1e7,1e6,15e6*6/21+10000,10000]:
 print('load, Vout for trip',load,trip+1.24*r/54900*R/load)
print('min,max resistors and Vref only',1.215*(1+(R+45300)*.99/(54900*1.01)),1.265*(1+(R+45300)*1.01/(54900*.99)))
print('i_ref .5u shift',.5e-6*(R+45300))
print('clamp at 0.6 input and 220:',(220/R+.6/1e4)/(1/R+1/r+1/1e4))
print('U1 range',1.169*(1+1.87*.99/1.01)-.5e-6*18700*.99,1.217*(1+1.87*1.01/.99)+.5e-6*18700*1.01)
print('U1 nominal temp increase',.101*(5.25-3.424)*225.3)
