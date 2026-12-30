#!/bin/zsh
# Makes every picture the site uses for one scene, from its finished export. ./site/pictures.sh city
set -e; H=${0:A:h}; SC=$1; W=$(mktemp -d); C="/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"; cd $H
make() { blender -b --python-exit-code 1 -P make_assets.py -- $SC 2>&1 | grep -E "Error|SITE" || true }
K=1 OUT=$W/full make & K=.75 OUT=$W/site make & wait
mkdir -p img/$SC; cp $W/site/scene.json img/$SC/
for f in $W/full/*.jpg; do cwebp -quiet -m 6 -q 78 $f -o img/$SC/${f:t:r}.webp & done     # full size, because the page moves in close
cwebp -quiet -m 6 -q 74 $W/site/base.jpg -o img/$SC/base-small.webp
cwebp -quiet -m 6 -q 70 -alpha_q 80 $W/full/shade.png -o img/$SC/shade.webp
# a still of the whole scene with a record on it, drawn by the same code as the page
{ echo "<style>body{margin:0;overflow:hidden}.s *{position:absolute;display:block}.s{width:2560px;height:1664px;position:relative}#p,#d{left:0;top:0;transform-origin:0 0}#l{width:512px;height:512px;border-radius:50%;background-size:cover;transform:rotate(-24deg);mask:radial-gradient(closest-side,#000 97%,#0000)}#arm{background-size:100% 700%;background-position:0 0}</style><div class=s><img src=full/base.jpg style='left:0;top:0'><div id=n></div><canvas id=d width=1424 height=104></canvas><div id=arm></div><div id=p style='width:512px;height:512px'><div id=l></div></div><img id=sh src=full/shade.png></div><script>const info="; cat $W/full/scene.json; echo ";const R=${RECORD:-0},T=['Harlem - Bill Withers','Desolation Row - Bob Dylan','You Shook Me - Led Zeppelin','Caroline, No - The Beach Boys'][R];"; sed -n '/^function onto/,/^}/p' app.js; cat <<'J'
const $=i=>document.getElementById(i),at=(e,[x,y,w,h])=>Object.assign(e.style,{left:x+'px',top:y+'px',width:w+'px',height:h+'px'})
at($('n'),info.now);at($('arm'),info.arm);at($('sh'),info.shade);$('n').style.background=`url(full/cover${R}.jpg) 0 0/100% 100%`;$('l').style.backgroundImage=`url(full/label${R}.jpg)`;$('arm').style.backgroundImage='url(full/arm.jpg)'
$('p').style.transform=onto(512,512,info.label);$('d').style.transform=onto(1424,104,info.display)
const m=document.createElement('canvas');m.width=178;m.height=13;const s=m.getContext('2d');s.font='9px Monaco';s.fillStyle='#fff';[...T.toUpperCase()].forEach((c,i)=>s.fillText(c,5+i*6,10));const o=s.getImageData(0,0,178,13).data,c=$('d').getContext('2d')
for(let y=0;y<13;y++)for(let x=0;x<178;x++){c.fillStyle=o[(y*178+x)*4+3]>110?info.lit:info.dim;c.fillRect(x*8+.6,y*8+.6,6.8,6.8)}
J
echo "</script>"; } > $W/still.html
"$C" --headless=new --user-data-dir=$W/chr --allow-file-access-from-files --hide-scrollbars --window-size=2560,1664 --virtual-time-budget=4000 --no-first-run --disable-background-networking --screenshot=$W/still.png "file://$W/still.html" 2>/dev/null & P=$!
for i in {1..80}; do sleep .5; [[ -s $W/still.png ]] && break; done; sleep 1; kill $P 2>/dev/null || true   # Chrome can linger after the picture is written
cwebp -quiet -m 6 -q 76 -resize 2200 0 $W/still.png -o img/$SC/room.webp
cp $W/still.png ${STILL:-$W/still.png} 2>/dev/null || true
