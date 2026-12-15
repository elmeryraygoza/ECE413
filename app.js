const API = 'https://l4o0vozvnk.execute-api.us-east-2.amazonaws.com';
const CLIENT = '70qdbvgqe6ln6us9aga54l6a2m';
const COGNITO = 'https://cognito-idp.us-east-2.amazonaws.com/';
const $ = id => document.getElementById(id);
// Add registration controls at runtime; the original HTML and CSS stay unchanged.
const registration = document.createElement('section');
registration.className = 'card difference-card';
registration.innerHTML = `<h2>Register a Sensor</h2><form id="deviceForm" class="threshold-form"><div class="input-group"><label for="deviceId">Device ID</label><input id="deviceId" placeholder="NODE_001 or NODE_002" required></div><button type="submit" class="btn-primary">Register Device</button></form><p id="connectionStatus" role="status"></p>`;
document.querySelector('.sensors-grid').before(registration);
// The supplied HTML has a References link but no corresponding section.
const references = document.createElement('section');
references.id = 'references'; references.className = 'card about-section';
references.innerHTML = `<h2>References</h2><ul class="ref-list"><li><a href="https://docs.aws.amazon.com/iot/">AWS IoT documentation</a></li><li><a href="https://docs.aws.amazon.com/cognito/">Amazon Cognito documentation</a></li><li><a href="https://learn.adafruit.com/adafruit-sht31-d-temperature-and-humidity-sensor-breakout">Adafruit SHT31 guide</a></li><li>AI assistance: ChatGPT was used for integration and debugging. Team should complete the required AI-use documentation.</li></ul>`;
$('dashboard').append(references);
let session = null, timer = null, busy = false;
const dirty = new Set(), pending = new Map();
function feedback(message,type='success') { $('feedbackBanner').textContent=message; $('feedbackBanner').className='banner '+type; }
async function cognito(action,body) {
 const r=await fetch(COGNITO,{method:'POST',headers:{'Content-Type':'application/x-amz-json-1.1','X-Amz-Target':'AWSCognitoIdentityProviderService.'+action},body:JSON.stringify(body)});
 const d=await r.json(); if(!r.ok) throw new Error(d.message || d.__type || 'Authentication failed'); return d;
}
function tab(mode) {
 for(const [m,id] of [['login','loginForm'],['register','registerForm']]) $(id).classList.toggle('hidden',m!==mode);
 for(const m of ['login','register']) $('tab-'+m).classList.toggle('active',m===mode);
}
function ui() {
 $('authSection').classList.toggle('hidden',!!session); $('dashboard').classList.toggle('hidden',!session);
 $('authBtn').textContent=session?'Log Out':'Log In'; $('userBadge').textContent=session?.email||''; $('userBadge').classList.toggle('hidden',!session);
 clearInterval(timer); timer=null; dirty.clear(); pending.clear();
 for(const i of [1,2]) { $('card-sensor-'+i).hidden=true; $('card-sensor-'+i).classList.add('hidden'); $('form-sensor-'+i).reset(); }
 comparison(); if(session){poll();timer=setInterval(poll,3000);}
}
function logout(){session=null;ui();tab('login');}
async function api(path,body) {
 const current=session; if(!current) throw new Error('Log in first');
 if(Date.now()>=current.expires-30000){logout();throw new Error('Session expired. Log in again.');}
 const r=await fetch(API+path,{method:body?'POST':'GET',headers:{Authorization:'Bearer '+current.access,...(body?{'Content-Type':'application/json'}:{})},...(body?{body:JSON.stringify(body)}:{})});
 const d=await r.json(); if(session!==current)throw new Error('Session changed');
 if(r.status===401){logout();throw new Error('Session expired or unauthorized');} if(!r.ok)throw new Error(d.error||d.message||'HTTP '+r.status);return d;
}
function submit(id,fn){$(id).addEventListener('submit',async e=>{e.preventDefault();const b=e.target.querySelector('button[type=submit],button:not([type])');if(b)b.disabled=true;try{await fn();}catch(err){feedback(err.message,'error');}finally{if(b)b.disabled=false; if(id.startsWith('form-sensor-')) {const i=Number(id.slice(-1)); if(pending.has(i)) b.disabled=true;}}});}
submit('registerForm',async()=>{const email=$('regEmail').value.trim().toLowerCase();const d=await cognito('SignUp',{ClientId:CLIENT,Username:email,Password:$('regPassword').value,UserAttributes:[{Name:'email',Value:email}]});$('registerForm').reset();$('loginEmail').value=email;tab('login');if(!d.UserConfirmed)throw new Error('Account created but not confirmed. Ask the administrator to check the Pre sign-up trigger.');feedback('Account created. Log in.');});
submit('loginForm',async()=>{const email=$('loginEmail').value.trim().toLowerCase();const d=await cognito('InitiateAuth',{ClientId:CLIENT,AuthFlow:'USER_PASSWORD_AUTH',AuthParameters:{USERNAME:email,PASSWORD:$('loginPassword').value}});if(!d.AuthenticationResult)throw new Error('Additional authentication challenge: '+d.ChallengeName);const a=d.AuthenticationResult;session={email,access:a.AccessToken,expires:Date.now()+a.ExpiresIn*1000};$('loginForm').reset();ui();feedback('Logged in.');});
$('authBtn').onclick=async()=>{if(!session){tab('login');return;}const access=session.access;logout();try{await cognito('GlobalSignOut',{AccessToken:access});feedback('Logged out.');}catch(e){feedback('Local session cleared; server sign-out failed: '+e.message,'error');}};
$('tab-login').onclick=()=>tab('login');$('tab-register').onclick=()=>tab('register');
submit('deviceForm',async()=>{await api('/nodes',{deviceId:$('deviceId').value.trim().toUpperCase()});feedback('Device registered.');poll();});
function number(v){return v!==null&&v!==undefined&&v!==''&&Number.isFinite(Number(v));}
function normalize(d){if(!d)return null;return {...d,thresholds:d.thresholds||{good:d.goodThreshold,bad:d.badThreshold,terrible:d.terribleThreshold}};}
function fresh(d){return d&&number(d.updatedAt)&&Date.now()-Number(d.updatedAt)<30000&&Date.now()-Number(d.updatedAt)>-10000&&number(d.temperature)&&number(d.humidity);}
function render(i,d){const p='s'+i;const card=$('card-sensor-'+i);card.hidden=!d;card.classList.toggle('hidden',!d);if(!d)return;const live=fresh(d);const state=['good','bad','terrible','off'].includes(d.outputState)?d.outputState:'unknown';
 $(p+'-temp').textContent=number(d.temperature)?Number(d.temperature).toFixed(1)+' °C':'-- °C';$(p+'-hum').textContent=number(d.humidity)?Number(d.humidity).toFixed(1)+' %':'-- %';$(p+'-mode').textContent=d.mode||'--';$(p+'-reported-led').textContent=state;$(p+'-updated').textContent=number(d.updatedAt)?new Date(Number(d.updatedAt)).toLocaleString():'Never';$(p+'-stage-badge').className='stage-badge stage-'+(live?state:'unknown');$(p+'-stage-text').textContent=live?state.toUpperCase():'STALE / OFFLINE';
 const t=d.thresholds;const valid=['good','bad','terrible'].every(k=>number(t[k]));
 if(!dirty.has(i)&&!pending.has(i)){for(const k of ['good','bad','terrible'])$(p+'-'+k).value=valid?t[k]:'';$(p+'-mode-select').value=d.mode==='manual'?'manual':'auto';$(p+'-manual-led').value=['good','bad','terrible'].includes(d.manualOutput)?d.manualOutput:'good';}
 $(p+'-manual-led').disabled=$(p+'-mode-select').value!=='manual';
 const q=pending.get(i);if(q){const match=live&&Number(d.updatedAt)>q.sent&&d.mode===q.body.mode&&(d.mode!=='manual'||state===q.body.manualOutput)&&['good','bad','terrible'].every(k=>number(t[k])&&Math.abs(Number(t[k])-q.body.thresholds[k])<0.01);if(match||Date.now()-q.sent>30000){pending.delete(i);feedback(match?'Device '+d.deviceId+' reported requested settings.':'No matching device report yet for '+d.deviceId,match?'success':'error');}}
 $('btn-update-'+i).disabled=!live||pending.has(i);
}
function comparison(a,b){const ok=fresh(a)&&fresh(b);$('diff-temp').textContent=ok?Math.abs(a.temperature-b.temperature).toFixed(1)+' °C':'-- °C';$('diff-hum').textContent=ok?Math.abs(a.humidity-b.humidity).toFixed(1)+' %':'-- %';$('balance-summary').textContent=ok?'Live comparison of both registered zones.':'Waiting for fresh readings from both registered nodes.';}
async function poll(){if(!session||busy)return;busy=true;const current=session;try{const d=await api('/nodes');if(current!==session)return;const a=normalize(d.devices.find(x=>x.deviceId==='NODE_001')),b=normalize(d.devices.find(x=>x.deviceId==='NODE_002'));render(1,a);render(2,b);comparison(a,b);$('connectionStatus').textContent='API connected · '+d.devices.length+' registered device(s)';}catch(e){if(current===session){$('connectionStatus').textContent='API error: '+e.message;for(const i of [1,2]){$('btn-update-'+i).disabled=true;$('s'+i+'-stage-text').textContent='API UNAVAILABLE';$('s'+i+'-stage-badge').className='stage-badge stage-unknown';}comparison();}}finally{busy=false;}}
for(const i of [1,2]){const p='s'+i;for(const k of ['good','bad','terrible','mode-select','manual-led'])$(p+'-'+k).addEventListener('input',()=>{dirty.add(i);$(p+'-manual-led').disabled=$(p+'-mode-select').value!=='manual';});submit('form-sensor-'+i,async()=>{const thresholds=Object.fromEntries(['good','bad','terrible'].map(k=>[k,Number($(p+'-'+k).value)]));if(!(thresholds.good>=-40&&thresholds.good<thresholds.bad&&thresholds.bad<thresholds.terrible&&thresholds.terrible<=125))throw new Error('Enter ascending thresholds between -40 and 125 °C.');const deviceId='NODE_00'+i,mode=$(p+'-mode-select').value;const body={deviceId,mode,manualOutput:mode==='manual'?$(p+'-manual-led').value:null,thresholds};const sent=Date.now();await api('/nodes/'+deviceId+'/command',body);dirty.delete(i);pending.set(i,{body,sent});feedback('Command accepted by API; waiting for device report.');poll();});}
ui();

// Keep the existing navigation behavior.
document.querySelectorAll('.nav-links a').forEach(link=>link.addEventListener('click',()=>{document.querySelectorAll('.nav-links a').forEach(a=>a.classList.remove('active'));link.classList.add('active');}));
