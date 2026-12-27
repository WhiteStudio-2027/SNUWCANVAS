import { StrictMode, useEffect, useState, type DragEvent } from 'react';
import { createRoot } from 'react-dom/client';
import { listen, send, type Job, type GenerateState, type Print3dState } from './bridge';
import Viewer from './Viewer';
import './style.css';
import Generate from './Generate';

const DETAILS = [[512, '512 · 빠름'], [1024, '1024 · 균형'], [1536, '1536 · 정밀']] as const;
const FACES = [[5000, '5천'], [20000, '2만'], [50000, '5만'], [100000, '10만'], [200000, '20만'], [500000, '50만']] as const;
const ESTIMATE: Record<number, string> = { 512: '약 5분', 1024: '약 5분', 1536: '10분 이상' };

const duration = (seconds: number) => {
  const s = Math.round(seconds);
  return s < 60 ? `${s}초` : `${Math.floor(s / 60)}분 ${s % 60}초`;
};
const title = (job: Job) => job.name || job.id.slice(0, 8);

function jobStatus(job: Job) {
  if (job.state === 'done') return job.local ? `완료 · ${job.detail}` : '완료 · 받는 중…';
  if (job.state === 'running') return `${job.stageLabel || '생성 중'} · ${duration(job.seconds)}`;
  if (job.state === 'queued') return job.queue > 0 ? `대기 ${job.queue}번째` : '대기 중';
  return job.state === 'cancelled' ? '취소됨' : '실패';
}

function readDrop(event: DragEvent) {
  event.preventDefault();
  const file = event.dataTransfer.files[0];
  if (!file || file.size > 20 * 1024 * 1024) return;
  const reader = new FileReader();
  reader.onload = () => send({ type: 'dropInput', name: file.name, data: String(reader.result).split(',')[1] ?? '' });
  reader.readAsDataURL(file);
}

function Form({ state }: { state: Print3dState }) {
  const [seed, setSeed] = useState('');
  useEffect(() => setSeed(state.seed >= 0 ? String(state.seed) : ''), [state.seed]);
  const waiting = state.jobs.filter(j => j.state === 'queued' || j.state === 'running').length;
  return (
    <aside className="panel form">
      <div className="segment">
        <button onClick={() => send({ type: 'mode2d' })}>2D 이미지</button>
        <button className="on">3D 모델</button>
      </div>
      <div className={`drop${state.input ? ' filled' : ''}`} onClick={() => send({ type: 'chooseInput' })}>
        {state.input
          ? <img src={`/data/input?v=${state.input.version}`} alt={state.input.name} />
          : <p>참조 이미지를 선택하거나 여기로 끌어 놓으세요<small>PNG · JPG · WebP, 20MB 이하</small></p>}
        {state.input && <button className="clear" title="지우기" onClick={e => { e.stopPropagation(); send({ type: 'clearInput' }); }}>×</button>}
      </div>
      <label>디테일</label>
      <div className="segment">
        {DETAILS.map(([v, text]) => <button key={v} className={state.detail === v ? 'on' : ''} onClick={() => send({ type: 'set', key: 'detail', value: String(v) })}>{text}</button>)}
      </div>
      <label>면 수</label>
      <div className="segment">
        {FACES.map(([v, text]) => <button key={v} className={state.faces === v ? 'on' : ''} onClick={() => send({ type: 'set', key: 'faces', value: String(v) })}>{text}</button>)}
      </div>
      <label>시드</label>
      <div className="seed">
        <div className="segment">
          <button className={state.seedMode === 'random' ? 'on' : ''} onClick={() => send({ type: 'set', key: 'seedMode', value: 'random' })}>랜덤</button>
          <button className={state.seedMode === 'fixed' ? 'on' : ''} onClick={() => send({ type: 'set', key: 'seedMode', value: 'fixed' })}>고정</button>
        </div>
        {state.seedMode === 'fixed' && (
          <input value={seed} inputMode="numeric" placeholder="12345" maxLength={10}
            onChange={e => setSeed(e.target.value.replace(/\D/g, ''))}
            onBlur={() => seed && send({ type: 'set', key: 'seed', value: seed })}
            onKeyDown={e => e.key === 'Enter' && e.currentTarget.blur()} />
        )}
      </div>
      <button className="primary" disabled={!state.input || state.submitting} onClick={() => send({ type: 'submit' })}>
        {state.submitting ? '보내는 중…' : '3D 모델 만들기'}
      </button>
      <p className="hint">예상 시간: {ESTIMATE[state.detail]} (RTX 3060 기준)</p>
      {waiting > 0 && <p className="hint">진행 중인 작업 {waiting}개 · 한 번에 하나씩 처리합니다</p>}
      {state.note && <p className="note">{state.note}</p>}
    </aside>
  );
}

function Stage({ job }: { job?: Job }) {
  if (!job) return <div className="viewer"><p className="overlay">모델을 선택하면 여기에 표시됩니다</p></div>;
  if (job.state === 'done' && job.local) return <Viewer key={job.id} url={`/data/model/${job.id}`} />;
  const text = job.state === 'done' ? '모델을 불러오는 중…'
    : job.state === 'running' ? `${job.stageLabel || '모델'} 단계 진행 중 · ${duration(job.seconds)} 경과`
    : job.state === 'queued' ? '대기열에서 순서를 기다리는 중입니다'
    : job.error || (job.state === 'cancelled' ? '취소된 작업입니다' : '모델을 만들지 못했습니다');
  return <div className="viewer"><p className={`overlay${job.state === 'error' ? ' bad' : ''}`}>{text}</p></div>;
}

function Jobs({ state, job }: { state: Print3dState; job?: Job }) {
  const active = job && (job.state === 'queued' || job.state === 'running');
  const done = job?.state === 'done' && job.local;
  return (
    <aside className="panel jobs">
      <header>
        <h2>내 3D 모델</h2>
        <button disabled={state.refreshing} onClick={() => send({ type: 'refresh' })}>{state.refreshing ? '확인 중…' : '새로고침'}</button>
      </header>
      <ul>
        {state.jobs.length === 0 && <li className="empty">아직 만든 모델이 없습니다</li>}
        {state.jobs.map(j => (
          <li key={j.id} className={j.id === state.selected ? 'on' : ''} onClick={() => send({ type: 'select', id: j.id })}>
            {j.thumb ? <img src={`/data/thumb/${j.id}`} alt="" /> : <span className="thumb" />}
            <div>
              <strong>{title(j)}</strong>
              <small className={j.state}>{jobStatus(j)}</small>
              {j.state === 'running' && <progress value={j.progress} max={100} />}
            </div>
          </li>
        ))}
      </ul>
      {job && (
        <footer>
          {job.bytes > 0 && <small>{(job.bytes / 1048576).toFixed(1)} MB</small>}
          <div className="segment">
            <button disabled={!done} onClick={() => send({ type: 'save', id: job.id })}>GLB 저장</button>
            <button disabled={!done} onClick={() => send({ type: 'openFolder', id: job.id })}>폴더 열기</button>
            <button onClick={() => send({ type: active ? 'cancel' : 'delete', id: job.id })}>{active ? '취소' : '삭제'}</button>
          </div>
        </footer>
      )}
    </aside>
  );
}

function App() {
  const [state, setState] = useState<Print3dState | GenerateState | null>(null);
  useEffect(() => listen(setState), []);
  useEffect(() => {
    const key = (e: KeyboardEvent) => { if (e.ctrlKey && e.key === ',') { e.preventDefault(); send({ type: 'settings' }); } };
    window.addEventListener('keydown', key);
    return () => window.removeEventListener('keydown', key);
  }, []);
  if (!state) return null;
  if (state.type === 'generate') return <Generate state={state} />;
  const job = state.jobs.find(j => j.id === state.selected);
  const blocked = !state.signedIn ? '로그인한 뒤 3D 모델을 만들 수 있습니다.'
    : state.support < 0 ? state.serverNote || '서버가 3D 생성을 지원하지 않습니다.' : '';
  return (
    <main onDragOver={e => e.preventDefault()} onDrop={readDrop}>
      {blocked
        ? <aside className="panel form">
            <div className="segment">
              <button onClick={() => send({ type: 'mode2d' })}>2D 이미지</button>
              <button className="on">3D 모델</button>
            </div>
            <p className="note">{blocked}</p>
          </aside>
        : <Form state={state} />}
      <Stage job={job} />
      <Jobs state={state} job={job} />
    </main>
  );
}

createRoot(document.getElementById('root')!).render(<StrictMode><App /></StrictMode>);
