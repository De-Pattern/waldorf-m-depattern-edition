from tour import *
def up(nor):
    b=make();watch(b);b.nor=bytearray(nor);b.run(3000);b.starting=False;post(b,10,0,0);b.run(60);return b
