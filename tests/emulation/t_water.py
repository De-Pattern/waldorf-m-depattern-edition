import sys;sys.argv=['x','3']
from lcd import *
b=make2();watch(b);b.run(2500);b.starting=False;post(b,10,0,0);b.run(60)
for _ in range(5):turn(b,PAGE,1,200)
dial(b,12,6,30);dial(b,13,3,120);b.run(500)
press(b,25,500);b.run(400)
seek(b,MIX,'MIX>Effect');dial(b,12,int(sys.argv[2]) if len(sys.argv)>2 else 5,120);b.run(3500);b.run(1);b.lcd.image().save('water1.png')
dial(b,14,70);dial(b,13,20);b.run(3000);b.lcd.image().save('water2.png')
turn(b,PAGE,1,300);b.run(2500);b.lcd.image().save('water3.png')
print('effect page dead',b.dead)
