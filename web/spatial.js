'use strict';
// Millimetres and degrees on the wire. The local browser mirrors the same defaults.
(() => {
  const get=id=>document.getElementById(id);
  const host=window.chrome?.webview;
  const desk=get('desk'), panels=desk.panels;
  const controls=[...get('poseFields').querySelectorAll('lumen-slider')];
  const cameraControls=[...get('cameraFields').querySelectorAll('lumen-slider')];
  const cameraMode=get('cameraMode');
  let camera=[0,0,0,0,0,0], editingCamera=false, look=null;
  const choices=[get('roomLeft'),get('roomRight')];
  const mode=get('roomMode');
  const native=get('roomPreview');
  const layoutKey=location.search==='?selftest=1'?'lumen.test.room.v1':'lumen.room.v1';
  const save=get('saveRoom'),load=get('loadRoom'),note=get('layoutNote');
  const initial=()=>[[-720,0,1800,0,1280],[720,0,1800,0,1280]];
  let poses=initial(), selected=0, spatial=false, drag=null;
  let previousFold=[], pending=0;

  // CSS axes point right, down and towards the viewer. Convert to the room's
  // right/up/forward basis at the boundary, also when constructing a pick ray.
  function viewRotation() {
    return new DOMMatrix().rotateAxisAngle(0,0,1,-camera[5])
      .rotateAxisAngle(1,0,0,camera[4]).rotateAxisAngle(0,1,0,camera[3]);
  }
  function ray(e) {
    const b=desk.getBoundingClientRect(),f=desk.clientWidth/2;
    const p=new DOMPoint((e.clientX-b.left-b.width/2)/f,(e.clientY-b.top-b.height/2)/f,-1,0)
      .matrixTransform(viewRotation().inverse());
    return {x:p.x,y:-p.y,z:-p.z};
  }
  function project() {
    if(!spatial) return;
    // At 90 degrees horizontal FOV the focal length is half the viewport width.
    const f=desk.clientWidth/2;
    desk.style.perspective=f+'px';
    const rotation=viewRotation().toString();
    panels.forEach((panel,index)=>{
      const [x,y,z,angle,width]=poses[index];
      const unit=f/1000;
      panel.style.transform='translateZ('+f+'px) '+rotation+' translate3d('+
        (x-camera[0])*unit+'px,'+(camera[1]-y)*unit+'px,'+(camera[2]-z)*unit+'px) '+
        'rotateY('+angle+'deg) scale('+width*unit/640+')';
    });
  }
  function refresh() {
    const pose=poses[selected];
    const label=selected?'Rechts':'Links';
    if(host) {
      get('native').querySelector('strong').textContent='Arbeitsfläche · '+label;
      get('dimensions').value=pose[4]+' × '+Math.round(pose[4]*9/16)+' mm';
      get('panelSize').style.width=pose[4]/30+'%';
    }
    get('roomTools').hidden=!spatial;
    mode.textContent=spatial?'Flache Ansicht':'Raumansicht';
    desk.toggleAttribute('spatial',spatial);
    if (!spatial) {
      desk.removeAttribute('tabindex');
      desk.removeAttribute('aria-describedby');
      desk.style.removeProperty('perspective');
      for(const panel of panels) panel.style.removeProperty('transform');
      return;
    }
    desk.tabIndex=0;
    desk.setAttribute('aria-describedby','cameraHelp');
    get('poseFields').hidden=editingCamera;
    get('cameraFields').hidden=!editingCamera;
    cameraMode.toggleAttribute('primary',editingCamera);
    cameraMode.control.setAttribute('aria-pressed',String(editingCamera));
    const distance=Math.hypot(...camera.slice(0,3).map((v,i)=>pose[i]-v));
    get('roomReadout').value=label+' · '+(distance/1000).toFixed(2).replace('.',',')+' m zum Mittelpunkt';
    choices.forEach((button,i)=>{
      button.toggleAttribute('primary',!editingCamera && selected===i);
      button.control.setAttribute('aria-pressed',String(!editingCamera && selected===i));
    });
    controls.forEach((field,i)=>{if(field.value!==pose[i]) field.value=pose[i]});
    cameraControls.forEach((field,i)=>{if(field.value!==camera[i]) field.value=camera[i]});
    desk.activate(panels[selected]);
    project();
  }
  function submit(command) {
    refresh();
    if (host) {
      pending++;
      host.postMessage('room:'+command);
    }
  }
  function change(index,values) {
    editingCamera=false;
    selected=index;
    poses[index]=values.map((v,i)=>Math.max(+controls[i].getAttribute('min'),
      Math.min(+controls[i].getAttribute('max'),Math.round(v))));
    submit('pose '+index+' '+poses.flat().join(' '));
  }
  function moveCamera(values) {
    if(drag) return;
    editingCamera=true;
    camera=values.map((v,i)=>Math.max(+cameraControls[i].getAttribute('min'),
      Math.min(+cameraControls[i].getAttribute('max'),Math.round(v))));
    submit('camera '+camera.join(' '));
  }
  cameraControls.forEach((field,i)=>field.addEventListener('lumen-input',e=>{
    const next=camera.slice();
    next[i]=e.detail.value;
    moveCamera(next);
  }));
  cameraMode.addEventListener('lumen-action',()=>{
    editingCamera=true;
    refresh();
    desk.focus({preventScroll:true});
  });
  get('centerCamera').addEventListener('lumen-action',()=>moveCamera([0,0,0,0,0,0]));
  desk.addEventListener('pointerdown',e=>{
    if(!spatial || drag || look || e.target!==desk || !e.isPrimary || e.button!==0) return;
    desk.focus({preventScroll:true});
    desk.setPointerCapture(e.pointerId);
    look={id:e.pointerId,x:e.clientX,y:e.clientY,original:camera.slice()};
  });
  desk.addEventListener('pointermove',e=>{
    if(look?.id!==e.pointerId) return;
    const next=look.original.slice();
    next[3]+=(e.clientX-look.x)*90/desk.clientWidth;
    next[4]-=(e.clientY-look.y)*90/desk.clientWidth;
    moveCamera(next);
  });
  function endLook(restore) {
    if(!look) return;
    const {id,original}=look;
    look=null;
    if(desk.hasPointerCapture(id)) desk.releasePointerCapture(id);
    if(restore) moveCamera(original);
  }
  for(const name of ['pointerup','pointercancel','lostpointercapture'])
    desk.addEventListener(name,e=>{if(look?.id===e.pointerId) endLook(name!=='pointerup')});
  desk.addEventListener('keydown',e=>{
    if(!spatial || e.target!==desk || e.ctrlKey || e.metaKey || e.altKey) return;
    if(e.key==='Escape') return endLook(true);
    if(look) return;
    const step=e.shiftKey?150:50;
    const angle=camera[3]*Math.PI/180;
    const next=camera.slice();
    let sideways=0,forward=0;
    switch(e.key.toLowerCase()) {
      case 'w':forward=step;break;
      case 's':forward=-step;break;
      case 'a':sideways=-step;break;
      case 'd':sideways=step;break;
      case 'q':next[1]-=step;break;
      case 'e':next[1]+=step;break;
      case 'arrowleft':next[3]-=2;break;
      case 'arrowright':next[3]+=2;break;
      case 'arrowup':next[4]+=2;break;
      case 'arrowdown':next[4]-=2;break;
      case 'r':next.fill(0);break;
      default:return;
    }
    e.preventDefault();
    next[0]+=sideways*Math.cos(angle)+forward*Math.sin(angle);
    next[2]+=forward*Math.cos(angle)-sideways*Math.sin(angle);
    moveCamera(next);
  });
  function readLayout() {
    const data=JSON.parse(localStorage.getItem(layoutKey));
    if(data===null) return null;
    if(data.version!==1 || ![0,1].includes(data.selected) ||
       !Array.isArray(data.poses) || data.poses.length!==2 ||
       !data.poses.every(p=>Array.isArray(p) && p.length===controls.length &&
          p.every((v,i)=>Number.isInteger(v) && v>=+controls[i].getAttribute('min') &&
            v<=+controls[i].getAttribute('max')))) throw Error('layout');
    return data;
  }
  function unavailable() {
    note.textContent='Kein gültiges lokales Layout verfügbar.';
    load.disabled=true;
  }
  try {load.disabled=!readLayout()} catch {unavailable()}
  save.addEventListener('lumen-action',()=>{
    try {
      localStorage.setItem(layoutKey,JSON.stringify({version:1,poses,selected}));
      load.disabled=false;
      note.textContent='Anordnung lokal gespeichert.';
    } catch {note.textContent='Lokales Speichern ist nicht verfügbar.'}
  });
  load.addEventListener('lumen-action',()=>{
    try {
      const data=readLayout();
      if(!data) return unavailable();
      cancel();
      poses=data.poses;
      change(data.selected,poses[data.selected]);
      note.textContent='Anordnung geladen.';
    } catch {unavailable()}
  });
  function cancel() {
    if(!drag) return;
    const {index,original,handle,id}=drag;
    drag=null;
    if(handle.hasPointerCapture(id)) handle.releasePointerCapture(id);
    change(index,original);
  }
  mode.addEventListener('lumen-action',()=>{
    endLook(true);
    cancel();
    spatial=!spatial;
    if(spatial) {
      previousFold=panels.map(panel=>panel.collapsed);
      for(const panel of panels) {
        panel.cancelMove();
        panel.collapsed=false;
      }
    } else {
      panels.forEach((panel,i)=>{panel.collapsed=previousFold[i] || false});
    }
    submit(spatial?'on':'off');
  });
  get('arrange').addEventListener('lumen-action',()=>{
    cancel();
    if(!spatial) return desk.reset();
    selected=0;
    poses=initial();
    submit('reset');
  });
  choices.forEach((button,i)=>button.addEventListener('lumen-action',()=>change(i,poses[i])));
  controls.forEach((field,i)=>field.addEventListener('lumen-input',e=>{
    const pose=poses[selected].slice();
    pose[i]=e.detail.value;
    change(selected,pose);
  }));

  panels.forEach((panel,index)=>{
    const handle=panel.handle;
    function select() {
      if(spatial && (index!==selected || editingCamera) && !drag && !look) change(index,poses[index]);
    }
    panel.addEventListener('pointerdown',select);
    panel.addEventListener('focusin',select);
    handle.addEventListener('pointerdown',e=>{
      if(!spatial || drag || look || e.button!==0 || !e.isPrimary) return;
      const original=poses[index].slice();
      // Intersect the viewing ray with the panel, then drag at the hit's world Z.
      const direction=ray(e);
      const slope=Math.tan(original[3]*Math.PI/180);
      const depth=(original[2]-camera[2]+slope*(camera[0]-original[0]))/(direction.z-slope*direction.x);
      if(!Number.isFinite(depth) || depth<100 || direction.z<=.001) return;
      handle.setPointerCapture(e.pointerId);
      handle.focus({preventScroll:true});
      drag={handle,index,original,id:e.pointerId,x:direction.x*depth,y:direction.y*depth,z:direction.z*depth};
    });
    function move(e) {
      if(!drag || drag.handle!==handle || drag.id!==e.pointerId) return;
      const p=drag.original.slice();
      const direction=ray(e);
      if(direction.z<=.001) return;
      p[0]+=direction.x*drag.z/direction.z-drag.x;
      p[1]+=direction.y*drag.z/direction.z-drag.y;
      change(index,p);
    }
    handle.addEventListener('pointermove',move);
    handle.addEventListener('pointerup',e=>{
      if(drag?.id===e.pointerId) {move(e);drag=null}
    });
    for(const name of ['pointercancel','lostpointercapture'])
      handle.addEventListener(name,e=>{if(drag?.id===e.pointerId) cancel()});
    handle.addEventListener('keydown',e=>{
      if(!spatial) return;
      if(e.key==='Escape') return cancel();
      const delta={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,1],ArrowDown:[0,-1]}[e.key];
      if(!delta || drag) return;
      e.preventDefault();
      const p=poses[index].slice();
      const step=e.shiftKey?100:20;
      p[0]+=step*delta[0]; p[1]+=step*delta[1];
      change(index,p);
    });
  });
  new ResizeObserver(project).observe(desk);
  if(host) {
    const xr=get('roomXR'),status=get('xrStatus');
    let connected=false;
    const messages={
      idle:'',test:'',waiting:'OpenXR · Warte auf die Freigabe der Brille …',
      active:'OpenXR · Stereo aktiv.',
      tracking:'OpenXR · Warte auf gültige Kopfposition und Blickrichtung …',
      runtime:'Keine aktive OpenXR-Laufzeit gefunden. Die Monitorvorschau bleibt verfügbar.',
      headset:'Keine kompatible Brille gefunden. Brille verbinden und XR erneut starten.',
      init:'OpenXR konnte nicht initialisiert werden.',
      d3d:'Die OpenXR-Laufzeit bietet keine passende Direct3D-11-Anbindung.',
      adapter:'Grafikkarte nicht kompatibel. Direct3D schließen und XR direkt starten.',
      stereo:'Die Brille bietet keine unterstützte Stereoansicht.',
      session:'Die OpenXR-Sitzung konnte nicht eingerichtet werden.',
      format:'Kein kompatibles Farbformat für die Brille gefunden.',
      output:'Die Bildpuffer der Brille konnten nicht angelegt werden.',
      preview:'Die Direct3D-Vorschau konnte nicht geöffnet werden.',
      lost:'OpenXR-Verbindung unterbrochen. XR kann erneut gestartet werden.'
    };
    function showXR(active,state,hands=0) {
      connected=active;
      xr.disabled=false;
      xr.textContent=active?'XR beenden':'XR starten';
      status.textContent=messages[state]??messages.init;
      if(state==='active') {
        status.textContent+=hands
          ? ' Zum Anordnen auf eine Fläche zeigen, bis der Rahmen weiß wird. Daumen und Zeigefinger schließen und zum Bestätigen öffnen. In der Mitte verschieben, an einer Ecke skalieren, am Seitengriff vor oder zurück bewegen zum Drehen.'
          : ' Handtracking nicht verfügbar. Flächen am PC anordnen.';
        if(hands===2) status.textContent+=' Mit beiden Händen dieselbe Fläche greifen, um sie zu skalieren und zu drehen.';
      }
      status.hidden=!status.textContent;
    }
    xr.hidden=false;
    xr.addEventListener('lumen-action',()=>{
      xr.disabled=true;
      status.hidden=false;
      status.textContent=connected?'OpenXR wird beendet …':'Suche OpenXR-Brille …';
      host.postMessage(connected?'xr:stop':'xr:start');
    });
    native.hidden=false;
    native.addEventListener('lumen-action',()=>get('showGraphics').click());
    host.addEventListener('message',({data})=>{
      if(data?.type==='xr') showXR(Boolean(data.active),data.state,data.hands);
      if(data?.type==='graphics') {
        if(!data.active) showXR(false,'idle');
        native.textContent=data.active?'Direct3D schließen':'Direct3D öffnen';
      }
      if(data?.type!=='room') return;
      if(data.reply && pending) pending--;
      if(pending) return;
      poses=data.poses;
      camera=data.camera;
      selected=data.focus;
      spatial=Boolean(data.active);
      refresh();
    });
  }
})();
