/* HydroCasa: UX independente. Não acessa state, history ou APIs de medição. */
(()=>{
'use strict';
const q=s=>document.querySelector(s),qa=s=>[...document.querySelectorAll(s)];
const names={dashboard:'Resumo',calendar:'Calendário',analysis:'Detalhes',activities:'Registrar atividade',settings:'Configurações'};
const nav=q('.dashboard-shortcuts'),metrics=q('.metrics-grid'),compare=q('.comparison-grid');
if(!nav)return;
let fromHistory=false;
const tabs=qa('.dashboard-shortcuts .tab');
nav.setAttribute('role','tablist');nav.setAttribute('aria-label','Seções do painel');
nav.addEventListener('keydown',e=>{
 const i=tabs.indexOf(document.activeElement);
 if(i<0)return;
 let target;
 if(e.key==='ArrowRight')target=(i+1)%tabs.length;
 if(e.key==='ArrowLeft')target=(i+tabs.length-1)%tabs.length;
 if(e.key==='Home')target=0;
 if(e.key==='End')target=tabs.length-1;
 if(target!==undefined){e.preventDefault();tabs[target].focus();tabs[target].click();}
});
for(const t of tabs){
 const pane=q('#'+t.dataset.panel);
 t.setAttribute('role','tab');t.id='hydro-tab-'+t.dataset.panel;
 t.setAttribute('aria-controls',t.dataset.panel);
 if(pane){pane.setAttribute('role','tabpanel');pane.setAttribute('aria-labelledby',t.id);pane.tabIndex=-1;}
}
function tabActive(){return tabs.find(t=>t.classList.contains('active'))?.dataset.panel||'dashboard';}
function apply(id,scroll=false){
 if(!Object.hasOwn(names,id))id='dashboard';
 for(const tab of tabs){const selected=tab.dataset.panel===id;tab.setAttribute('aria-selected',String(selected));tab.tabIndex=selected?0:-1;}
 const overview=id==='dashboard';
 metrics.hidden=!overview;
 compare.hidden=!overview;
 for(const selector of ['#overviewHeading','#overviewReadings','#deviceHelp','#como-funciona']){
  q(selector).hidden=!overview;
 }
 document.body.dataset.uxTab=id;
 const pane=overview?q('#overviewTitle'):q('#'+id);
 if(scroll&&pane&&!q('#dashboard-page').hidden){requestAnimationFrame(()=>{(overview?pane:nav).scrollIntoView({behavior:matchMedia('(prefers-reduced-motion: reduce)').matches?'instant':'smooth',block:'start'});pane.focus({preventScroll:true});});}
}
function navigate(id,scroll=true,push=true){
 if(!Object.hasOwn(names,id))return;
 if(tabActive()!==id){tabs.find(t=>t.dataset.panel===id)?.click();}
 apply(id,scroll);
 if(push&&!fromHistory){const u=new URL(location.href);u.hash=id==='dashboard'?'visao-geral':id==='analysis'?'analise':id==='activities'?'atividades':id==='calendar'?'calendario':'sistema';if(u.href!==location.href)history.pushState({hydroTab:id},'',u);}
}
tabs.forEach(t=>t.addEventListener('click',()=>{if(!fromHistory)navigate(t.dataset.panel,true,true);}));
const hashToId={'#visao-geral':'dashboard','#calendario':'calendar','#analise':'analysis','#atividades':'activities','#sistema':'settings'};
function routeHash(){
 if(q('#dashboard-page').hidden)return;
 const tab=hashToId[location.hash.toLowerCase()];
 const id=tab||'dashboard';
 fromHistory=true;
 if(tabActive()!==id)tabs.find(t=>t.dataset.panel===id)?.click();
 apply(id,!!tab);
 fromHistory=false;
}
window.addEventListener('hydrocasa:overview',routeHash);
window.addEventListener('hashchange',routeHash);
// Carregamentos e F5 sempre iniciam no cabeçalho, sem rolar para a aba.
const initialTab=hashToId[location.hash.toLowerCase()]||'dashboard';
fromHistory=true;
if(tabActive()!==initialTab)tabs.find(t=>t.dataset.panel===initialTab)?.click();
apply(initialTab,false);
fromHistory=false;
try{history.scrollRestoration='manual';}catch{}
const scrollToPageTop=()=>window.scrollTo({top:0,left:0,behavior:'instant'});
scrollToPageTop();
window.addEventListener('load',scrollToPageTop,{once:true});
window.addEventListener('pageshow',scrollToPageTop);
document.querySelectorAll('a[href="#top"],[aria-label*="voltar ao topo" i]').forEach(link=>{
 link.addEventListener('click',event=>{
  event.preventDefault();
  const url=new URL(location.href);url.hash='top';
  history.replaceState(history.state,'',url);
  window.scrollTo({top:0,left:0,behavior:window.matchMedia('(prefers-reduced-motion: reduce)').matches?'instant':'smooth'});
 });
});
function repaint(){
 const live=document.body.dataset.connectionState==='online';
 const map=q('.pipe-diagram'),tag=q('.water-map .live-dot');
 if(map)map.classList.toggle('ux-no-live',!live);
 if(tag)tag.textContent=live?'● AO VIVO':'◌ SEM LEITURA ATUAL';
 const d=q('#donut');if(d)d.dataset.uxEmpty=d.dataset.empty==='true'?'true':'false';
 const theme=q('#themeBtn');if(theme){const dark=document.body.classList.contains('dark');theme.setAttribute('aria-pressed',String(dark));theme.setAttribute('aria-label',dark?'Ativar modo claro':'Ativar modo escuro');}
 const status=q('#statusText');if(status&&status.textContent.trim()==='Monitorando'&&!live)status.textContent='Aguardando conexão';
}
new MutationObserver(repaint).observe(document.body,{attributes:true,attributeFilter:['class','data-connection-state']});
setInterval(repaint,1500);repaint();
const legend=q('.diagram-legend');
if(legend){legend.innerHTML='<span>Entrada: abastecimento</span><span>Y: divisão da água</span><span>S1: sensor do ramal 01</span><span>S2: sensor do ramal 02</span><span>Depósito / reuso: saída da maquete</span>';}
})();


/* Reset local independente: não chama APIs, não toca na lógica do ESP32 nem altera cálculos. */
(()=>{
'use strict';
const open=document.getElementById('hydroResetOpen');
const dialog=document.getElementById('hydroResetDialog');
const agree=document.getElementById('hydroResetAgree');
const confirm=document.getElementById('hydroResetConfirm');
const cancel=document.getElementById('hydroResetCancel');
const feedback=document.getElementById('hydroResetFeedback');
if(!open||!dialog||!agree||!confirm||!cancel||!feedback)return;
const keyPattern=/^hydrocasa(?:[.:_-]|$)/i;
function removeProjectKeys(storage){
 const keys=[];
 for(let i=0;i<storage.length;i++){const key=storage.key(i);if(key&&keyPattern.test(key))keys.push(key);}
 keys.forEach(key=>storage.removeItem(key));
}
open.addEventListener('click',()=>{
 agree.checked=false;confirm.disabled=true;feedback.hidden=true;feedback.textContent='';
 if(typeof dialog.showModal==='function')dialog.showModal();
 else if(window.confirm('Apagar os dados do HydroCasa salvos neste navegador? Essa ação não apaga os dados internos do ESP32.')){
  performReset();
 }
});
agree.addEventListener('change',()=>{confirm.disabled=!agree.checked;});
cancel.addEventListener('click',()=>dialog.close());
function performReset(){
 confirm.disabled=true;cancel.disabled=true;
 try{
  removeProjectKeys(window.localStorage);
  removeProjectKeys(window.sessionStorage);
  // Impede apenas que o cenário automático padrão reapareça após a limpeza.
  window.sessionStorage.setItem('hydrocasa:reset-local-pendente','1');
  window.location.replace(window.location.pathname);
 }catch(e){
  feedback.textContent='Não foi possível concluir a limpeza neste navegador. Verifique as permissões de armazenamento e tente novamente.';
  feedback.hidden=false;cancel.disabled=false;confirm.disabled=!agree.checked;
 }
}
confirm.addEventListener('click',()=>{if(!agree.checked)return;performReset();});
})();
