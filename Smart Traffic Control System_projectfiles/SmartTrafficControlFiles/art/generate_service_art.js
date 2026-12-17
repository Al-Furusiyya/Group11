// Our bigger vehicle sprites, rendered into a constant Verilog row table.
// We keep the exact same flat VGA palette and 2:1 road projection.
// Run with Node only when editing the art. Quartus uses the included .vh.
const fs = require("fs");
const path = require("path");
const W=56,H=44,AX=28,AY=30;
const C={black:0,road:1,white:2,gray:3,yellow:4,red:5,darkred:6,
  green:7,darkgreen:8,darkyellow:9,mint:10,teal:11,redside:12,
  gold:13,glass:14,light:15};
function sprite(type,dir){
  const pixels=Array.from({length:H},()=>Array(W).fill(0));
  // t is the length of the vehicle. s goes toward its right-hand side.
  const world=(t,s)=>dir===0?[-s,-t]:dir===1?[-t,s]:dir===2?[s,t]:[t,-s];
  const project=([t,s,z])=>{const [e,n]=world(t,s);return [AX+2*(e-n),AY-e-n-z];};
  function polygon(vertices,color){
    const p=vertices.map(project);
    for(let y=0;y<H;y++)for(let x=0;x<W;x++){
      let inside=false;
      for(let i=0,j=p.length-1;i<p.length;j=i++){
        const [xi,yi]=p[i],[xj,yj]=p[j];
        if((yi>y+.5)!==(yj>y+.5) && x+.5<(xj-xi)*(y+.5-yi)/(yj-yi)+xi)inside=!inside;
      }
      if(inside)pixels[y][x]=16+color;
    }
  }
  const top=(a,b,l,r,z,c)=>polygon([[a,l,z],[b,l,z],[b,r,z],[a,r,z]],c);
  const side=(a,b,s,lo,hi,c)=>polygon([[a,s,lo],[b,s,lo],[b,s,hi],[a,s,hi]],c);
  const end=(t,l,r,lo,hi,c)=>polygon([[t,l,lo],[t,r,lo],[t,r,hi],[t,l,hi]],c);
  const nearS=world(0,1).reduce((a,b)=>a+b,0)<0?1:-1;
  const nearT=world(1,0).reduce((a,b)=>a+b,0)<0?1:-1;
  function box(a,b,w,lo,hi,roof,flank,face){
    side(a,b,nearS*w,lo,hi,flank);
    end(nearT>0?b:a,-w,w,lo,hi,face);
    top(a,b,-w,w,hi,roof);
  }
  function wheels(length,w){
    for(const t of [-length*.68,length*.65]){
      side(t-1.05,t+1.05,nearS*(w+.08),0,3,C.black);
      side(t-.43,t+.43,nearS*(w+.1),.5,1.7,C.gray);
    }
  }
  function cabWindows(a,b,w,z){
    side(a+.3,b-.55,nearS*w,z-2.5,z-.5,C.glass);
    if(nearT>0)end(b,-w+.42,w-.42,z-2.8,z-.8,C.glass);
  }
  function lights(a,z){
    top(a,a+1.4,-1.8,1.8,z+.04,C.black);
    top(a+.12,a+1.28,-1.65,-.12,z+.12,C.red);
    top(a+.12,a+1.28,.12,1.65,z+.12,C.mint);
  }
  switch(type){
    case 1: { // Ambulance: raised patient box and a shorter front cab.
      const w=2.55;wheels(6.6,w);
      box(-6.6,6.6,w,1.3,4,C.white,C.gold,C.yellow);
      // The raised rear compartment is the recognizable van shape.
      if(nearT>0){box(-6.6,2.4,w,3,10,C.light,C.yellow,C.white);box(2.4,6.6,w,3,6.5,C.white,C.gold,C.white);}
      else {box(2.4,6.6,w,3,6.5,C.white,C.gold,C.white);box(-6.6,2.4,w,3,10,C.light,C.yellow,C.white);}
      side(-6.4,2.25,nearS*w,4,5,C.red);
      side(-5.7,-3.7,nearS*w,6.3,8.8,C.glass);
      side(-2.9,-.6,nearS*w,6.3,8.8,C.white);
      side(-2.1,-1.4,nearS*w,6.5,8.8,C.red);
      side(-2.8,-.7,nearS*w,7.25,8.0,C.red);
      cabWindows(2.45,6.6,w,6.5);
      top(-4.1,-.3,-.45,.45,10.05,C.red);
      top(-2.7,-1.7,-1.55,1.55,10.06,C.red);
      lights(.65,10);wheels(6.6,w);break;
    }
    case 2: { // Fire truck: red cab, equipment compartments, roof ladder.
      const w=2.6;wheels(8,w);
      box(-8,8,w,1.2,4,C.red,C.darkred,C.redside);
      if(nearT>0){box(-8,3,w,3,8,C.red,C.redside,C.darkred);box(3,8,w,3,9,C.red,C.redside,C.red);}
      else {box(3,8,w,3,9,C.red,C.redside,C.red);box(-8,3,w,3,8,C.red,C.redside,C.darkred);}
      for(let t=-7.3;t<2;t+=3)side(t,t+2.25,nearS*w,3.9,7,C.gray);
      side(-7.8,2.8,nearS*w,3.4,4.15,C.white);
      cabWindows(3,8,w,9);lights(5,9);
      top(-7.5,2.3,-1.35,-.8,8.05,C.gray);
      top(-7.5,2.3,.8,1.35,8.05,C.gray);
      for(let t=-7.2;t<2;t+=1.6)top(t,t+.48,-1.35,1.35,8.1,C.white);
      wheels(8,w);break;
    }
    case 3: { // Police sedan: lower profile, dark doors, red/mint bar.
      const w=2.3;wheels(5.2,w);
      box(-5.2,5.2,w,1.2,4.5,C.white,C.teal,C.white);
      box(-2.7,2.7,w-.3,4.3,7,C.white,C.glass,C.glass);
      side(-3.3,3.2,nearS*w,2.3,3.65,C.black);
      side(-.8,.8,nearS*w,2.3,3.65,C.white);
      lights(-.7,7);wheels(5.2,w);break;
    }
    case 4: { // School bus: long yellow box, repeated windows, black trim.
      const w=2.6;wheels(8.5,w);
      box(-8.5,8.5,w,1.4,9.5,C.yellow,C.gold,C.yellow);
      side(-8.3,8.3,nearS*w,3.3,4.1,C.black);
      side(-8.3,8.3,nearS*w,4.5,5.1,C.black);
      for(let t=-7.9;t<6;t+=2.8)side(t,t+2.0,nearS*w,6,8.55,C.glass);
      side(6.35,8.1,nearS*w,4.2,8.45,C.black);
      side(6.6,7.85,nearS*w,6,8.3,C.glass);
      if(nearT>0)end(8.5,-w+.3,w-.3,6.1,8.6,C.glass);
      else end(-8.5,-1.1,1.1,6,8.4,C.glass);
      top(-7.4,7.4,-1.5,-1.1,9.55,C.darkyellow);
      top(-7.4,7.4,1.1,1.5,9.55,C.darkyellow);
      top(-7.8,-6.9,-2.2,-1.45,9.6,C.red);
      top(-7.8,-6.9,1.45,2.2,9.6,C.red);
      wheels(8.5,w);break;
    }
  }
  return pixels;
}
let table="// Generated from art/generate_service_art.js. 56 x 44, 5 bits per pixel.\n";
table+="function [279:0] service_row;\n input [10:0] address;\n begin case(address)\n";
for(let type=1;type<=4;type++)for(let dir=0;dir<4;dir++){
  sprite(type,dir).forEach((row,y)=>{
    if(row.every(v=>v===0))return;
    let packed=0n;for(const p of row)packed=(packed<<5n)|BigInt(p);
    table+=`  11'd${type*256+dir*64+y}: service_row=280'h${packed.toString(16).padStart(70,"0")};\n`;
  });
}
table+="  default:service_row=0;\n endcase end\nendfunction\n";
table+=`function [4:0] service_sprite_pixel;
 input [9:0] px,py;
 input integer anchor_x,anchor_y;
 input [1:0] direction;
 input [2:0] service;
 integer sx,sy;
 reg [279:0] row;
 begin
  sx=$signed({1'b0,px})-anchor_x+28;
  sy=$signed({1'b0,py})-anchor_y+30;
  service_sprite_pixel=0;row=0;
  if(sx>=0 && sx<56 && sy>=0 && sy<44)begin
   row=service_row({service,direction,sy[5:0]});
   service_sprite_pixel=row[(55-sx)*5+:5];
  end
 end
endfunction
`;
fs.writeFileSync(path.join(__dirname,"service_art.vh"),table);
