"""The three drum machines: which row is what (as each one names them), and what they play. X loud, x, o, g quiet; a line repeats"""
L = {
 'HERZRASEN': dict(BD=0, SD=1, RS=2, CP=3, BT=4, LT=5, MT=6, HT=7, CH=8, OH=9, CY=10, CB=11),
 'DICHT': dict(BD=0, SD=1, CP=2, HH=3, OH=4, RD=5, PC=6, FM=7),
 'T000R!': dict(BD=0, SD=1, LT=2, HT=3, RS=4, CP=5, CH=6, OH=7, CR=8, RD=9)}
_ = '.' * 16
def rep(s, n): return s * n
def machines(machine): return [
  machine('KICK', 'HERZRASEN', {
    'INTRO': dict(BD=rep('X...X...X...X...', 1) + 'X...X...X...X.g.', RS='...x..o....x..o.' + '...x..o..o.x..o.', CP=_ + '............o...', MT='..........g..o..' + _, LT=_ + '......g..o....g.', CB='..o.....o....o..' * 2),
    'BUILD': dict(BD='X...X...X...X...' * 2 + 'X...X...X...X...' + 'X...X...........', RS='...x..o....x..o.' * 3 + 'x..x..x..x..x.x.', CP='....X.......X...' * 3 + '....X...X.X.XXXX', SD=_ * 2 + 'g...g...g...g...' + 'g.g.o.o.xxxxXXXX', HT=_ * 3 + '........o.o.x.x.', CB='..o.....o....o..' * 3 + _),
    'DROP': dict(BD='X...X...X...X...' + 'X...X...X...X..x', CP='....X.......X...' + '....X.......X..o', RS='...x..o....x..o.' + '..x..x..x..x.o..', LT='..........o..x..' + _, MT=_ + '......o..x....o.', HT='.......g......g.' * 2, CB='..o..o....o.....' * 2, CY='X...............' + _),
    'OUT': dict(BD='X...X...X...X...' + 'X...X...X...X.x.', CP='....X.......X...' + '....X...X..X.XXX', RS='...x..o....x..o.' * 2, LT=_ + '..........x.x.xx', MT=_ + '......x.x.......', HT=_ + '..x.x...........', CB='..o.....o....o..' + _)}, -4.0),
  machine('TOPS', 'DICHT', {
    'INTRO': dict(HH='g.o.g.x.g.o.g.xg' * 2, OH='..x...x...x...x.' * 2, PC='.....o......o...' + '.....o....o.....', FM='x.........o.....' + 'x.....o.........', RD=_ + '............g.g.'),
    'BUILD': dict(HH='gogxgogxgogxgogx' * 4, OH='..x...x...x...x.' * 3 + _, PC='.....o......o...' * 3 + '.o.o.o.o.o.o.o.o', FM='x.........o.....' * 2 + 'x.....x.....x...' * 2, SD=_ * 3 + '....g.g.g.o.o.o.', RD='....g.......g...' * 4),
    'DROP': dict(HH='gxoxgxoxgxoxgxox' * 2, OH='..X...X...X...X.' * 2, RD='x...x...x...x...' * 2, PC='...o.....o...o..' + '...o.....o..o..o', FM='x..x......x..x..' * 2, CP='....o.......o...' * 2),
    'OUT': dict(HH='gxoxgxoxgxoxgxox' + 'gxoxgxoxxxxxXXXX', OH='..x...x...x...x.' * 2, PC='...o.....o...o..' * 2, FM='x.........o.....' * 2, RD='x...x...x...x...' + _)}, -8.0),
  machine('PERC', 'T000R!', {   # (its patterns are 16 steps long)
    'INTRO': dict(LT='......o......o..', HT='.........o......', RS='o..o..o...o..o..', CH='x.x.x.x.x.x.x.x.', CP='....g.......g...', OH='..............g.'),
    'BUILD': dict(LT='......o......o..', HT='...o.....o......', RS='o..o..o...o..o..', CH='x.x.x.x.x.x.x.x.', SD='....o.......o...', OH='..............o.'),
    'FILL': dict(HT='....o...o.o.xxxx', RS='o..o..o..o..o.o.', CH='xxxxxxxxxxxxxxxx', SD='....o...o.o.xxxx', LT='o.o.....x.x.x...'),
    'DROP': dict(LT='......x......x..', HT='...o.....o......', RS='o..o..o...o..o..', CP='....X.......X...', CH='x.xxx.xxx.xxx.xx', OH='..............x.', RD='..x...x...x...x.'),
    'OUT': dict(LT='......x......x..', HT='...o.....o......', RS='o..o..o...o..o..', CP='....X.......X...', CH='x.x.x.x.x.x.x.x.', RD='..x...x...x...x.'),
    'END': dict(LT='......x...x.x.x.', HT='...o.....o.o.o.o', RS='o..o..o...o..o..', CP='....X...X..X.XXX', CH='x.x.x.x.x.x.x.x.', SD='........o.x.XXXX')},
    -9.0, parts=[(0, 16, 'INTRO'), (16, 12, 'BUILD'), (28, 4, 'FILL'), (32, 24, 'DROP'), (56, 4, 'OUT'), (60, 4, 'END')])]
