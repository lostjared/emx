// A small pixel grid keeps the title and skyline sharp at different window sizes.
(() => {
  const logo = document.querySelector("#logo").getContext("2d");
  const font = {
    S: [15,16,16,14,1,1,30], T: [31,4,4,4,4,4,4], A: [14,17,17,31,17,17,17],
    R: [30,17,17,30,20,18,17], F: [31,16,16,30,16,16,16], L: [16,16,16,16,16,16,31]
  };
  function title(y, color, stroke) {
    logo.fillStyle = color;
    [..."STARFALL"].forEach((letter, i) => font[letter].forEach((bits, row) => {
      for (let x = 0; x < 5; x++) {
        if (bits & (16 >> x)) logo.fillRect(2 + i * 16 + x * 2.8 - stroke, y + row * 2 - stroke,
          3 + stroke * 2, 2 + stroke * 2);
      }
    }));
  }
  const gold = logo.createLinearGradient(0, 0, 0, 16);
  for (const [y, c] of [[0,"#fffbd6"], [.48,"#ffe888"], [.49,"#ffcf55"], [1,"#ff9839"]])
    gold.addColorStop(y, c);
  title(4, "#120e32", 1);
  title(1, "#120e32", 1);
  title(3, "#b44a43", 0);
  title(1, gold, 0);

  const sky = document.querySelector("#sky");
  function paint() {
    let seed = 713;
    const random = () => (seed = seed * 16807 % 2147483647) / 2147483647;
    const scale = Math.max(2, Math.round(sky.clientWidth / 480));
    const w = sky.width = Math.ceil(sky.clientWidth / scale);
    const h = sky.height = Math.ceil(sky.clientHeight / scale);
    const ctx = sky.getContext("2d");
    const rect = (x, y, width, height, c) => {
      ctx.fillStyle = c;
      ctx.fillRect(Math.round(x), Math.round(y), Math.round(width), Math.round(height));
    };
    const gradient = ctx.createLinearGradient(0, 0, 0, h);
    ["#090d25","#171b49","#31265e","#634284","#f4938d","#291946"].forEach((c,i) =>
      gradient.addColorStop(i/5,c));
    rect(0,0,w,h,gradient);
    for (let i = 0; i < w * h / 270; ++i) {
      const x = random()*w, y = random()*h*.74;
      const color = ["#888bcd88","#ffcb9688","#a1baffaa","#fbecce"][i%4];
      rect(x,y,1,1,color);
      if (i%21 === 0) {
        rect(x-1,y,3,1,color);
        rect(x,y-2,1,5,color);
      }
    }
    for (const [x,y] of [[.08,.36],[.22,.15],[.73,.12],[.91,.48]]) {
      for (let n=0; n<19; ++n)
        rect(x*w+n*2,y*h-n,3,1,"rgba(178,241,255," + (1-n/19)*.65 + ")");
      rect(x*w,y*h,2,2,"white");
    }
    // Crescent with a pixel-stepped rim.
    const r = Math.round(Math.min(h*.066,w*.046));
    for (let dy = -r; dy <= r; ++dy) {
      const a = Math.sqrt(r*r-dy*dy);
      const b = Math.sqrt(Math.max(0,r*r-(dy+r*.34)**2));
      rect(w*.865-a,h*.19+dy,Math.max(0,Math.min(2*a,a-b+r*.54)),1,dy>r*.55 ? "#ffd89f":"#fff1cb");
    }
    function ridge(base, height, color, trees) {
      let noise = 0;
      for (let x=0; x<w; ++x) {
        noise = noise*.91 + random()*2-1;
        const y = h*(base + height*(Math.sin(x*.043)+.42*Math.sin(.118*x+base*25))) + noise;
        rect(x,y,1,h,color);
        if (trees && random()<.18) {
          const size = Math.round(random()*11+4);
          for (let t=0; t<size; ++t) {
            const half = Math.floor(t/4);
            rect(x-half,y-size+t,half*2+1,2,color);
          }
        }
      }
    }
    ridge(.75,.055,"#674079",false);
    ridge(.80,.04,"#3e2c65",false);
    ridge(.85,.035,"#201b46",true);
    ridge(.91,.02,"#0b0c22",true);
    // Mossy ledges framing the starting screen.
    for (const side of [0,1]) {
      const width = Math.floor(w*(side ? .18 : .22));
      for (let x=0; x<width; ++x) {
        const px = side ? w-1-x : x;
        const y = Math.round(h*(side ? .735 : .69)) + (x > width*.65 ? 6 : 0);
        const moss = Math.floor(random()*4);
        rect(px,y,1,h,"#0b0c22");
        rect(px,y,1,8+moss*2,"#282147");
        rect(px,y,1,3+moss,"#176461");
        rect(px,y,1,2,"#55eab2");
        if (random()<.27) rect(px,y-moss,1,moss,"#47b899");
        if (random()<.09) rect(px,y+6,1,random()*22,"#218172");
      }
    }
  }
  new ResizeObserver(paint).observe(sky);
})();
