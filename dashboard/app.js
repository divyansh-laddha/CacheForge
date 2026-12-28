'use strict';
const el = id => document.getElementById(id);
const colors = {FIFO:'#4175cf',LRU:'#e35b20',LFU:'#8151be','Aged LFU':'#09867b',Belady:'#82919b'};
const policies = Object.keys(colors).slice(0,4);
const names = {hotspot:'Stable hotspot',shifting:'Shifting hotspot',uniform:'Uniform random',scan:'Scan bursts',custom:'Custom trace',twitter017:'Cluster 17',twitter052:'Cluster 52'};
const description = {
  twitter017:'Twitter cluster 17 · 99,997 unique keys · GET and GETS only.',
  twitter052:'Twitter cluster 52 · 246,291 unique keys · GET and GETS only.',
  hotspot:'90% of draws target the same 128 keys. The rest sample 4,096 keys.',
  shifting:'The 128 most popular keys change across eight phases.',
  uniform:'All 4,096 keys have equal probability.',
  scan:'Each block mixes 768 hot requests with 256 unique scan keys.',
  custom:'Replayed from your integer request trace.'
};
const fmt = n => n.toLocaleString('en-US');
const pct = n => n.toLocaleString('en-US',{minimumFractionDigits:2,maximumFractionDigits:2}) + '%';
const live = location.origin === 'http://127.0.0.1:4173';
let data = [], csv = '', hidden = new Set(), capacities = [];
const header = 'workload,seed,requests,capacity,policy,hits,misses,evictions,hit_pct,mean_ns,req_s,optimal_hits,repeats';

function parse(text) {
  const lines = text.trim().split(/\r?\n/);
  if (lines.shift() !== header || !lines.length) throw Error('Select a CSV from CacheForge bench.');
  const columns = header.split(',');
  const groups = new Map();
  const workloads = new Map();
  const records = lines.map(line => {
    const parts = line.split(',');
    const row = {};
    if (parts.length !== columns.length) throw Error('Incomplete row.');
    columns.forEach((k,i) => {
      if (i === 0 || i === 4) row[k] = parts[i];
      else {
        if (!/^\d+(\.\d+)?$/.test(parts[i]) || !Number.isFinite(+parts[i])) throw Error('Invalid number.');
        row[k] = +parts[i];
      }
    });
    if (!Object.hasOwn(names,row.workload) || !policies.includes(row.policy) ||
        !row.requests || !row.capacity || row.hits + row.misses !== row.requests ||
        row.optimal_hits < row.hits || row.optimal_hits > row.requests ||
        Math.abs(row.hit_pct - 100*row.hits/row.requests) > .001)
      throw Error('Inconsistent data in the selected report.');
    const settings = [row.seed,row.requests,row.repeats].join(',');
    if (workloads.has(row.workload) && workloads.get(row.workload) !== settings)
      throw Error('Inconsistent settings for this workload.');
    workloads.set(row.workload,settings);
    const id = row.workload + ':' + row.capacity;
    if (!groups.has(id)) groups.set(id,new Set());
    if (groups.get(id).has(row.policy)) throw Error('Duplicate policy row.');
    groups.get(id).add(row.policy);
    return row;
  });
  if ([...groups.values()].some(group => group.size !== 4))
    throw Error('Use one complete benchmark report.');
  return records;
}

function load(text, source) {
  const rows = parse(text);
  data = rows;
  csv = text;
  const current = el('workload').value || 'shifting';
  const workloads = [...new Set(rows.map(r => r.workload))];
  if (source !== 'Recorded benchmark') {
    let option=el('dataset').querySelector('option[value="latest"]');
    if (!option) {
      option = new Option('', 'latest');
      el('dataset').add(option);
    }
    option.text = source;
    el('dataset').value = 'latest';
    latest = {text, source};
  }
  el('workload').replaceChildren(...workloads.map(w => new Option(names[w], w)));
  if (workloads.includes(current)) el('workload').value = current;
  el('source').textContent = source;
  el('notice').hidden = true;
  hidden.clear();
  chooseWorkload();
}

function chooseWorkload() {
  const old = +el('capacity').value || (el('workload').value.startsWith('twitter') ? 4096 : 256);
  capacities = [...new Set(data.filter(r=>r.workload===el('workload').value).map(r=>r.capacity))].sort((a,b)=>a-b);
  el('capacity').replaceChildren(...capacities.map(c=>new Option(fmt(c)+' entries', c)));
  if (capacities.includes(old)) el('capacity').value = old;
  render();
}

function render() {
  const work = el('workload').value, cap = +el('capacity').value;
  const rows = data.filter(r => r.workload===work && r.capacity===cap).sort((a,b)=>b.hits-a.hits);
  const top = rows[0], optimal = top.optimal_hits * 100/top.requests;
  const winners = rows.filter(r => r.hits === top.hits).map(r => r.policy);
  el('description').textContent = description[work];
  const twitter = work.startsWith('twitter');
  el('credit').hidden = !twitter;
  el('params').textContent = fmt(top.requests)+' requests'+(work==='custom'||twitter?'':'   ·   Seed '+top.seed)+'   ·   '+top.repeats+' runs';
  el('heading').textContent = 'Hit rate at '+fmt(cap)+' entries';
  el('bars').innerHTML = rows.map(r=>`<div><div class="barhead"><span>${r.policy}</span><span>${pct(r.hit_pct)}</span></div><div class="track"><div style="--c:${colors[r.policy]};width:${r.hit_pct}%"></div></div></div>`).join('');
  el('noteTitle').textContent = winners.length===1 ? top.policy+' leads on hit rate' : 'Tie for highest hit rate';
  const gap = top.optimal_hits - top.hits;
  el('noteBody').textContent = 'Belady’s offline limit is '+pct(optimal)+'. ' +
    (gap ? 'The best online result is '+fmt(gap)+(gap===1?' hit':' hits')+' short of that limit.' : 'The best online result matches it.');
  el('context').textContent = names[work]+'   /   '+fmt(cap)+' entries';
  el('rows').innerHTML = rows.map(r=>`<tr><td><i style="--c:${colors[r.policy]}"></i>${r.policy}</td><td>${fmt(r.hits)}</td><td>${fmt(r.misses)}</td><td>${fmt(r.evictions)}</td><td><b>${pct(r.hit_pct)}</b></td><td>${r.mean_ns.toFixed(1)} ns</td><td>${(r.req_s/1e6).toFixed(2)} M/s</td></tr>`).join('');
  chart();
}

function chart() {
  const work = el('workload').value, cap = +el('capacity').value;
  const metric = el('metric').value;
  const lines = metric==='hit_pct' ? [...policies,'Belady'] : policies;
  const subset = data.filter(r=>r.workload===work);
  const series = lines.map(p=>({p, values:capacities.map(c=>{
    const r=subset.find(r=>r.capacity===c && (p==='Belady'||r.policy===p));
    return p==='Belady' ? 100*r.optimal_hits/r.requests : r[metric]/(metric==='req_s'?1e6:1);
  })}));
  el('legend').innerHTML=lines.map(p=>`<button aria-pressed="${!hidden.has(p)}" data-policy="${p}"><i class="${p==='Belady'?'off':''}" style="--c:${colors[p]}"></i>${p}</button>`).join('');
  const box = el('chart'), w=box.clientWidth, h=box.clientHeight;
  const max = metric==='hit_pct'?100:Math.max(5,Math.ceil(Math.max(...series.flatMap(s=>s.values))/5)*5);
  const left=metric==='evictions'?60:38, right=w-18;
  const step=(right-left)/Math.max(1,capacities.length-1);
  const x=i=>capacities.length===1?(left+right)/2:left+i*step;
  const y=v=>h-30-(h-42)*v/max;
  let svg = '';
  for(let i=0;i<=5;i++){
    const val=i*max/5, pos=y(val);
    svg+=`<path d="M${left} ${pos}H${right}" stroke="#e3e8eb" stroke-dasharray="4 4"/><text x="${left-8}" y="${pos+4}" text-anchor="end">${fmt(val)}${metric==='hit_pct'?'%':''}</text>`;
  }
  const selected=x(capacities.indexOf(cap));
  svg+=`<path d="M${selected} 8V${h-28}" stroke="#94a1a8" stroke-dasharray="4 3"/>`;
  for (const {p,values} of series) {
    if (hidden.has(p)) continue;
    svg+=`<polyline points="${values.map((v,i)=>x(i)+','+y(v)).join(' ')}" fill="none" stroke="${colors[p]}" stroke-width="${p==='Belady'?1.8:2.6}" stroke-linejoin="round" ${p==='Belady'?'stroke-dasharray="6 4"':''}/>`;
    values.forEach((v,i)=>svg+=`<circle cx="${x(i)}" cy="${y(v)}" r="${capacities[i]===cap?5:3}" fill="white" stroke="${colors[p]}" stroke-width="2"/>`);
  }
  capacities.forEach((c,i)=>{
    if(c===cap || (i%Math.max(1,Math.ceil(38/step))===0 && Math.abs(x(i)-selected)>36))
      svg+=`<text x="${x(i)}" y="${h-7}" text-anchor="middle" font-weight="${c===cap?'bold':'normal'}">${c}</text>`;
    const title=series.filter(s=>!hidden.has(s.p)).map(s=>s.p+' '+s.values[i].toFixed(2)).join(' · ');
    svg+=`<rect class="target" data-cap="${c}" x="${x(i)-step/2}" y="0" width="${step}" height="${h}"><title>${c} entries · ${title}</title></rect>`;
  });
  box.innerHTML=`<svg viewBox="0 0 ${w} ${h}" role="img" aria-label="Policy comparison across capacities">${svg}</svg>`;
}

el('chart').onclick=e=>{if(e.target.dataset.cap){el('capacity').value=e.target.dataset.cap;render();}};
el('legend').onclick=e=>{
  const p=e.target.closest('button')?.dataset.policy;
  if (!p) return;
  if(hidden.has(p)) hidden.delete(p);
  else if(p==='Belady'||policies.filter(k=>!hidden.has(k)).length>1) hidden.add(p);
  chart();
};
el('metric').onchange=chart;
el('workload').onchange=chooseWorkload;
el('capacity').onchange=render;
el('export').onclick=()=>{
  const a=document.createElement('a');
  a.href=URL.createObjectURL(new Blob([csv],{type:'text/csv'}));
  a.download='cacheforge.csv';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
};
el('import').onclick=()=>el('file').click();
el('file').onchange=async e=>{
  try {
    const file=e.target.files[0];
    if(!file)return;
    if(file.size>200000)throw Error('Choose a CacheForge CSV under 200 KB.');
    load(await file.text(),'Imported report');
  } catch(err) {el('notice').hidden=false;el('notice').textContent=err.message;}
  finally {e.target.value='';}
};
el('online').hidden=el('submit').hidden=!live;
el('offline').hidden=live;
el('open').onclick=()=>el('modal').showModal();
el('close').onclick=()=>el('modal').close();
el('run').onsubmit=async e=>{
  e.preventDefault();
  if(!live)return;
  const form=new FormData(e.target);
  el('submit').disabled=true;
  el('status').textContent='Replaying all policies. This may take a minute…';
  try {
    const response=await fetch('/bench',{method:'POST',headers:{'Content-Type':'application/json'},
      body:JSON.stringify({count:+form.get('count'),seed:+form.get('seed')})});
    const text=await response.text();
    if(!response.ok)throw Error(text);
    load(text,'Local benchmark');
    el('modal').close();
    el('status').textContent='';
  } catch(err){el('status').textContent=err.message;}
  finally {el('submit').disabled=false;}
};
let latest;
el('dataset').onchange=()=>{
  const id=el('dataset').value;
  el('capacity').replaceChildren();
  if (id==='latest') load(latest.text,latest.source);
  else load(id==='twitter' ? window.twitterReport : window.sample,'Recorded benchmark');
};
el('dataset').onchange();
window.addEventListener('resize',chart);
