# Generuje komunikaty syntezatorem espeak-ng + MBROLA pl1 (Linux). Potem: python3 tools/wav2h.py
import subprocess, wave, array, os
clips = [("s120","sto dwadzieścia sekund"),("s90","dziewięćdziesiąt sekund"),("s60","sześćdziesiąt sekund"),("s30","trzydzieści sekund"),
 ("n10","dziesięć"),("n9","dziewięć"),("n8","osiem"),("n7","siedem"),("n6","sześć"),("n5","pięć"),("n4","cztery"),("n3","trzy"),("n2","dwa"),("n1","jeden"),("n0","zero")]
os.makedirs("voice", exist_ok=True)
for name, text in clips:
    subprocess.run(["espeak-ng","-v","mb-pl1","-s","165","-w","raw.wav",text],check=True,stderr=subprocess.DEVNULL)
    w=wave.open("raw.wav"); sr=w.getframerate(); a=array.array('h', w.readframes(w.getnframes())); w.close()
    thr=300
    i=0
    while i<len(a) and abs(a[i])<thr: i+=1
    j=len(a)-1
    while j>i and abs(a[j])<thr: j-=1
    i=max(0,i-int(sr*0.01)); j=min(len(a)-1,j+int(sr*0.03))
    seg=a[i:j+1]; pk=max(abs(x) for x in seg) or 1
    g=29000/pk
    seg=array.array('h',[max(-32767,min(32767,int(x*g))) for x in seg])
    o=wave.open(f"voice/{name}.wav","wb"); o.setnchannels(1); o.setsampwidth(2); o.setframerate(sr); o.writeframes(seg.tobytes()); o.close()
    print(f"{name:5s} {len(seg)/sr:.2f}s  {text}")
