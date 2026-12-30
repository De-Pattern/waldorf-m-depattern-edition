from lcd import *
b=make2();watch(b);b.run(2500);b.starting=False;post(b,10,0,0);b.run(60)
for _ in range(5):turn(b,PAGE,1,200)
dial(b,12,6,30);dial(b,13,3,120);b.run(500);press(b,25,500);b.run(400);I=[]
def shot():b.run(1200);I.append(b.lcd.image().convert('RGB').copy())
z=lambda *v:[ (dial(b,12+i,-130,1),dial(b,12+i,x,1)) for i,x in enumerate(v)]
seek(b,ENV,'VCA ENV>General');z(45,62,50,50);shot()
seek(b,ENV,'ENV>Punch');shot();dial(b,13,45);shot();dial(b,14,45);shot();dial(b,13,-90);dial(b,14,-90);shot();dial(b,14,50);dial(b,12,100);shot()
seek(b,ENV,'ENV>Curves');shot();dial(b,13,40);shot();dial(b,14,40);shot();dial(b,15,-40);shot()
seek(b,ENV,'WAVE ENV>Pts 1-2');z(40,110,50,30);shot()
seek(b,ENV,'WAVE ENV>Loop');shot();dial(b,13,1);shot();print(T);dial(b,12,3);shot();dial(b,14,3);shot();dial(b,15,2);shot()
o=Image.new('RGB',(4*326,((len(I)+3)//4)*246))
for i,x in enumerate(I):o.paste(x,(i%4*326,i//4*246))
o.save('/tmp/pic.png')
