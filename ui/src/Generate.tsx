import { useEffect, useRef, useState, type CSSProperties, type KeyboardEvent as ReactKeyboardEvent, type PointerEvent as ReactPointerEvent } from 'react';
import { send, type GenerateState } from './bridge';
import './generate.css';

const MODES = ['빠르게', '기본', '고품질', '사용자 지정'];

import { PromptArea, PromptEditor } from './PromptEditor';

function NumberField({ value, label, width, allowNegative, onCommit }: { value: string; label: string; width: number; allowNegative?: boolean; onCommit: (value: string) => void }) {
  const [text, setText] = useState(value);
  const [editing, setEditing] = useState(false);
  useEffect(() => { if (!editing) setText(value); }, [value, editing]);
  return (
    <input aria-label={label} style={{ width }} inputMode="numeric" value={editing ? text : value}
      onFocus={() => { setText(value); setEditing(true); }}
      onChange={e => setText(e.target.value.replace(allowNegative ? /[^0-9-]/g : /\D/g, ''))}
      onBlur={() => { setEditing(false); if (text && text !== value) onCommit(text); }}
      onKeyDown={e => e.key === 'Enter' && !e.ctrlKey && e.currentTarget.blur()} />
  );
}

function Choice({ label, value, options, onChange }: { label: string; value: string; options: string[]; onChange: (value: string) => void }) {
  return (
    <label className="choice">{label}
      <select value={value} onChange={e => onChange(e.target.value)}>
        {(options.includes(value) ? options : [...options, value]).map(o => <option key={o}>{o}</option>)}
      </select>
    </label>
  );
}

const param = (key: 'workflow_profile' | 'render_mode' | 'pixel_width' | 'pixel_height' | 'seed' | 'count') => (value: string) => send({ type: 'gen.param', key, value });

function Composer({ state }: { state: GenerateState }) {
  const canStop = state.repair || state.busy || state.queued > 0 || state.cancelling;
  const generateKey = (e: ReactKeyboardEvent) => {
    if (e.ctrlKey && e.key === 'Enter' && !e.nativeEvent.isComposing) { e.preventDefault(); send({ type: 'gen.generate' }); }
  };
  return (
    <section className="panel composer" onKeyDown={generateKey}>
      <div className="segment">
        <button className="on">2D 이미지</button>
        <button onClick={() => send({ type: 'gen.mode3d' })}>3D 모델</button>
      </div>
      <div className="row">
        <button onClick={() => send({ type: 'gen.sections' })}>{state.sectionsOpen ? '통합 입력' : '항목별 입력'}</button>
        <button onClick={() => send({ type: 'gen.tools' })}>입력 도구</button>
        <span className="grow" />
        <button onClick={() => send({ type: 'gen.layout', center: false })}>접기</button>
        <button onClick={() => send({ type: 'gen.details' })}>세부 기능</button>
        <button onClick={() => send({ type: 'gen.classic' })}>기존 화면</button>
      </div>
      {state.sectionsOpen && (
        <div className="tabs">
          {state.tabs.map((name, i) => <button key={name} className={i === state.tab ? 'on' : ''} onClick={() => send({ type: 'gen.tab', index: i })}>{name}</button>)}
        </div>
      )}
      <PromptEditor key={`${state.scope}|${state.tab}`} promptKey={`${state.scope}|${state.tab}`} value={state.prompt} suggest={state.suggest} />
      {state.promptError && <p className="bad">{state.promptError}</p>}
      <div className="prompt negative">
        <h3>제외할 내용</h3>
        <PromptArea key={state.scope} label="제외할 내용" value={state.negative}
          onText={value => send({ type: 'gen.negative', key: state.scope, value })} />
      </div>
      <Choice label="생성 모델" value={state.profile} options={state.profiles} onChange={param('workflow_profile')} />
      <div className="row">
        {state.pixel
          ? <>
              <Choice label="픽셀 너비" value={state.pixelWidth} options={state.pixelSizes} onChange={param('pixel_width')} />
              <Choice label="픽셀 높이" value={state.pixelHeight} options={state.pixelSizes} onChange={param('pixel_height')} />
            </>
          : <Choice label="품질 / 속도" value={state.mode} options={MODES} onChange={param('render_mode')} />}
        <label className="choice narrow">장수<NumberField label="장수" width={64} value={state.count} onCommit={param('count')} /></label>
      </div>
      <div className="row">
        <button onClick={() => send({ type: 'gen.seedMenu' })}>시드 ▾</button>
        <NumberField label="시드 (-1: 무작위)" width={190} allowNegative value={state.seed} onCommit={param('seed')} />
        <span className="grow" />
        {state.hardcore && <span className="bad">하드코어 모드</span>}
        <span className="dim">{state.pixel ? `${state.pixelWidth} × ${state.pixelHeight}` : `${state.width} × ${state.height}`}</span>
      </div>
      <div className="row">
        <button className="primary grow" onClick={() => send({ type: 'gen.generate' })}>
          {!state.signedIn ? '로그인하고 생성' : state.busy ? '+ 생성 예약' : '이미지 생성'}
        </button>
        <button className="stop" disabled={!canStop} onClick={() => send({ type: 'gen.stop' })}>{state.cancelling ? '중지 중' : '중지'}</button>
      </div>
      {(state.busy || state.repair) && <progress value={state.progress} max={100} />}
      {(state.status || state.queued > 0) && <p className="status">{state.status}{state.queued > 0 && ` · 예약 ${state.queued}`}</p>}
      {state.notice && <p className="note">서버 초기화 예약 · {state.notice}</p>}
    </section>
  );
}

function Preview({ state }: { state: GenerateState }) {
  const g = state.gallery;
  const has = g.selected >= 0;
  return (
    <section className="preview">
      <div className="picture" onDoubleClick={() => has && send({ type: 'gen.open' })}
        onContextMenu={e => { e.preventDefault(); if (has) send({ type: 'gen.select', revision: g.revision, index: g.selected, menu: true }); }}>
        {has ? <img src={`/data/full/${g.revision}/${g.selected}`} alt={g.name} /> : <p className="overlay">갤러리에서 이미지를 선택하세요</p>}
      </div>
      <p className="dim">{has && g.width > 0 ? `${g.width} × ${g.height} · ${Math.floor(g.bytes / 1024)} KB · ${g.name}` : ' '}</p>
      <div className="segment">
        <button title="이전" disabled={!g.count} onClick={() => send({ type: 'gen.step', delta: -1 })}>←</button>
        <button title="다음" disabled={!g.count} onClick={() => send({ type: 'gen.step', delta: 1 })}>→</button>
        <button disabled={!has} onClick={() => send({ type: 'gen.export' })}>저장</button>
        <button onClick={() => send({ type: 'gen.folder' })}>폴더</button>
        <button onClick={() => send({ type: 'gen.download' })}>URL</button>
        <button disabled={!has} onClick={() => send({ type: 'gen.open' })}>확대</button>
        <button className="danger" disabled={!has} onClick={() => send({ type: 'gen.delete' })}>삭제</button>
      </div>
    </section>
  );
}

function Gallery({ state, thumb, onThumb }: { state: GenerateState; thumb: number; onThumb: (size: number) => void }) {
  const g = state.gallery;
  const [search, setSearch] = useState(g.search);
  const list = useRef<HTMLDivElement>(null);
  const box = useRef<HTMLInputElement>(null);
  // A native rebuild empties the query; follow it unless the user is typing.
  useEffect(() => { if (document.activeElement !== box.current) setSearch(g.search); }, [g.search]);
  useEffect(() => { list.current?.querySelector('.on')?.scrollIntoView({ block: 'nearest' }); }, [g.selected, g.revision]);
  const grouped = g.groups.reduce((sum, x) => sum + x.count, 0) === g.count ? g.groups : [];
  const sections: { name: string; start: number; count: number }[] = [];
  let start = 0;
  for (const x of grouped.length ? grouped : [{ name: '', count: g.count }]) { sections.push({ ...x, start }); start += x.count; }
  return (
    <aside className="panel gallery">
      <div className="segment">
        <button className={g.all ? '' : 'on'} onClick={() => send({ type: 'gen.scope', all: false })}>현재 프로젝트</button>
        <button className={g.all ? 'on' : ''} disabled={!g.canAll} onClick={() => send({ type: 'gen.scope', all: true })}>내 전체</button>
      </div>
      <input ref={box} aria-label="이미지 검색" placeholder="이미지 검색" value={search}
        onChange={e => { setSearch(e.target.value); send({ type: 'gen.search', value: e.target.value }); }} />
      <input type="range" aria-label="썸네일 크기" title="썸네일 크기" min={100} max={320} step={10} value={thumb}
        onChange={e => onThumb(Number(e.target.value))} onPointerUp={() => send({ type: 'gen.layout', thumb })} onKeyUp={() => send({ type: 'gen.layout', thumb })} />
      <div className="thumbs" ref={list}>
        {g.count === 0 && <p className="dim">{g.scanning ? `이미지 목록 확인 중 · ${g.examined}` : g.warning || (g.all ? '표시할 이미지가 없습니다.' : '현재 프로젝트에 이미지가 없습니다.')}</p>}
        {sections.map(section => (
          <div key={`${section.name}|${section.start}`}>
            {section.name && <h3>{section.name} · {section.count}</h3>}
            <div className="grid">
              {Array.from({ length: section.count }, (_, n) => section.start + n).map(i => (
                <img key={`${g.revision}|${i}`} src={`/data/img/${g.revision}/${i}`} loading="lazy" alt="" draggable={false}
                  className={i === g.selected ? 'on' : ''}
                  onClick={() => send({ type: 'gen.select', revision: g.revision, index: i })}
                  onDoubleClick={() => send({ type: 'gen.select', revision: g.revision, index: i, open: true })}
                  onContextMenu={e => { e.preventDefault(); send({ type: 'gen.select', revision: g.revision, index: i, menu: true }); }} />
              ))}
            </div>
          </div>
        ))}
      </div>
    </aside>
  );
}

export default function Generate({ state }: { state: GenerateState }) {
  useEffect(() => {
    const key = (e: KeyboardEvent) => {
      const target = e.target as HTMLElement;
      if (/^(TEXTAREA|INPUT|SELECT)$/.test(target.tagName)) return;
      if (e.key === 'ArrowLeft' || e.key === 'ArrowRight') { e.preventDefault(); send({ type: 'gen.step', delta: e.key === 'ArrowLeft' ? -1 : 1 }); }
      else if (e.key === 'Delete') send({ type: 'gen.delete' });
    };
    window.addEventListener('keydown', key);
    return () => window.removeEventListener('keydown', key);
  }, []);
  // Sizes follow the saved layout, except for the one being dragged.
  const saved = state.layout;
  const [layout, setLayout] = useState(saved);
  const latest = useRef(saved);
  useEffect(() => { latest.current = saved; setLayout(saved); }, [saved.editor, saved.gallery, saved.thumb, saved.center]);
  const change = (part: Partial<typeof saved>) => { latest.current = { ...latest.current, ...part }; setLayout(latest.current); };
  const drag = (side: 'editor' | 'gallery') => ({
    onPointerDown: (e: ReactPointerEvent<HTMLDivElement>) => { e.preventDefault(); e.currentTarget.setPointerCapture(e.pointerId); },
    onPointerMove: (e: ReactPointerEvent<HTMLDivElement>) => {
      if (!e.currentTarget.hasPointerCapture(e.pointerId)) return;
      const main = e.currentTarget.parentElement!;
      const area = main.getBoundingClientRect();
      if (side === 'editor') {
        const left = main.firstElementChild!.getBoundingClientRect().left;
        change({ editor: Math.round(Math.min(Math.max(e.clientX - left, 300), Math.max(300, area.width - 420))) });
      } else {
        const preview = main.querySelector('.preview')!.getBoundingClientRect();
        const right = main.lastElementChild!.getBoundingClientRect().right;
        change({ gallery: Math.min(Math.max((right - e.clientX) / (right - preview.left), 0.15), 0.65) });
      }
    },
    onLostPointerCapture: () => send(side === 'editor' ? { type: 'gen.layout', editor: latest.current.editor } : { type: 'gen.layout', gallery: latest.current.gallery }),
    onDoubleClick: () => send(side === 'editor' ? { type: 'gen.layout', editor: 0 } : { type: 'gen.layout', gallery: 0.25 }),
  });
  const style = {
    '--editor': layout.editor > 0 ? `${layout.editor}px` : 'minmax(300px, 440px)',
    '--preview': `${(1 - layout.gallery) * 100}fr`, '--side': `${layout.gallery * 100}fr`, '--thumb': `${layout.thumb}px`,
  } as CSSProperties;
  return (
    <main className={layout.center ? 'generate' : 'generate collapsed'} style={style} onDragOver={e => e.preventDefault()} onDrop={e => e.preventDefault()}>
      {layout.center
        ? <Composer state={state} />
        : <button className="expand" title="입력 패널 펼치기" onClick={() => send({ type: 'gen.layout', center: true })}>▸</button>}
      <div className="splitter" title="끌어서 너비 조절" {...(layout.center ? drag('editor') : {})} />
      <Preview state={state} />
      <div className="splitter" title="끌어서 너비 조절" {...drag('gallery')} />
      <Gallery state={state} thumb={layout.thumb} onThumb={size => change({ thumb: size })} />
    </main>
  );
}
