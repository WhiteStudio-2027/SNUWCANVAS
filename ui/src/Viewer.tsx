import { useEffect, useRef, useState } from 'react';
import * as THREE from 'three';
import { OrbitControls } from 'three/examples/jsm/controls/OrbitControls.js';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { RoomEnvironment } from 'three/examples/jsm/environments/RoomEnvironment.js';

function dispose(root: THREE.Object3D) {
  root.traverse(node => {
    const mesh = node as THREE.Mesh;
    if (!mesh.isMesh) return;
    mesh.geometry.dispose();
    for (const material of [mesh.material].flat()) {
      for (const value of Object.values(material)) if (value instanceof THREE.Texture) value.dispose();
      material.dispose();
    }
  });
}

/** GPU model viewer. Renders only when the camera or the model changes. */
export default function Viewer({ url }: { url: string }) {
  const mount = useRef<HTMLDivElement>(null);
  const reset = useRef<() => void>(() => {});
  const [status, setStatus] = useState('모델을 불러오는 중…');
  const [info, setInfo] = useState('');

  useEffect(() => {
    const element = mount.current!;
    let renderer: THREE.WebGLRenderer;
    try { renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true }); }
    catch { setStatus('그래픽 가속을 사용할 수 없어 미리보기를 표시하지 못합니다.'); return; }
    renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
    renderer.toneMapping = THREE.NeutralToneMapping;
    element.appendChild(renderer.domElement);

    const scene = new THREE.Scene();
    const generator = new THREE.PMREMGenerator(renderer);
    const room = new RoomEnvironment();
    const environment = generator.fromScene(room, 0.04);
    scene.environment = environment.texture;
    const camera = new THREE.PerspectiveCamera(35, 1, 0.01, 100);
    const controls = new OrbitControls(camera, renderer.domElement);
    const draw = () => renderer.render(scene, camera);
    controls.addEventListener('change', draw);

    let model: THREE.Object3D | null = null;
    let closed = false;
    const resize = () => {
      const { clientWidth: w, clientHeight: h } = element;
      if (!w || !h) return;
      renderer.setSize(w, h);
      camera.aspect = w / h;
      camera.updateProjectionMatrix();
      draw();
    };
    const observer = new ResizeObserver(resize);
    observer.observe(element);

    new GLTFLoader().load(url, gltf => {
      if (closed) { dispose(gltf.scene); return; }
      model = gltf.scene;
      const box = new THREE.Box3().setFromObject(model);
      const size = box.getSize(new THREE.Vector3());
      model.position.sub(box.getCenter(new THREE.Vector3()));
      scene.add(model);
      const distance = (Math.max(size.x, size.y, size.z) || 1) * 2.2;
      camera.near = distance / 100;
      camera.far = distance * 100;
      camera.position.set(distance * 0.5, distance * 0.25, distance * 0.83);
      controls.target.set(0, 0, 0);
      controls.update();
      controls.saveState();
      reset.current = () => controls.reset();
      let faces = 0;
      model.traverse(node => {
        const geometry = (node as THREE.Mesh).geometry;
        if (geometry) faces += (geometry.index?.count ?? geometry.attributes.position.count) / 3;
      });
      setInfo(`${Math.round(faces).toLocaleString()} 면`);
      setStatus('');
      resize();
    }, undefined, () => { if (!closed) setStatus('미리보기를 만들 수 없습니다.'); });

    return () => {
      closed = true;
      observer.disconnect();
      controls.dispose();
      if (model) dispose(model);
      environment.dispose();
      generator.dispose();
      room.dispose();
      renderer.dispose();
      renderer.forceContextLoss();
      renderer.domElement.remove();
    };
  }, [url]);

  return (
    <div className="viewer">
      <div className="canvas" ref={mount} />
      {status && <p className="overlay">{status}</p>}
      {!status && (
        <div className="viewer-bar">
          <span>{info} · 드래그 회전 · 휠 확대 · 오른쪽 드래그 이동</span>
          <button onClick={() => reset.current()}>시점 초기화</button>
        </div>
      )}
    </div>
  );
}
