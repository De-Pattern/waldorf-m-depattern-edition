from t_env import *
for c in(-64,-45,-20,20,63):
    for A in(0,20,60):
        r,o,_=run({22:c},A,55,60,50,on=2500,off=200);n=np.argmax(o>=.9999);print('curve',c,'attack',A,'ticks to the top',n,'biggest step in the attack',np.diff(np.r_[0,o[:n+1]]).max().round(3),'stock',np.diff(np.r_[0,r[:n+1]]).max().round(3))
