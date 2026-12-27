import { useEffect, useRef, useState, type KeyboardEvent, type RefObject } from 'react';
import { send, type GenerateState } from './bridge';

type AreaProps = {
  value: string; label: string; onText: (text: string) => void; area?: RefObject<HTMLTextAreaElement | null>;
  onCaret?: () => void; onKey?: (e: KeyboardEvent<HTMLTextAreaElement>) => void; onBlur?: () => void;
};

// The textarea keeps its own text while it has focus, so a state echo never moves the caret.
export function PromptArea({ value, label, onText, area, onCaret, onKey, onBlur }: AreaProps) {
  const own = useRef<HTMLTextAreaElement>(null);
  const ref = area ?? own;
  const text = value.replace(/\r\n?/g, '\n');
  useEffect(() => {
    const el = ref.current;
    if (el && document.activeElement !== el && el.value !== text) el.value = text;
  }, [text, ref]);
  return <textarea ref={ref} aria-label={label} spellCheck={false} maxLength={65536} defaultValue={text}
    onInput={e => { onText(e.currentTarget.value); onCaret?.(); }} onKeyDown={onKey} onBlur={onBlur}
    onClick={onCaret} onKeyUp={e => { if (/^(Arrow(Left|Right)|Home|End)$/.test(e.key)) onCaret?.(); }} />;
}

// Same rules as weightedTag() in src/native/prompt_tags.hpp.
function weightedTag(source: string, caret: number, direction: number) {
  let begin = 0, end = source.length, round = 0, square = 0, escaped = false;
  for (let i = 0; i < source.length; i++) {
    const c = source[i];
    if (escaped) { escaped = false; continue; }
    if (c === '\\') { escaped = true; continue; }
    if (c === '(') round++;
    if (c === ')') round = Math.max(0, round - 1);
    if (c === '[') square++;
    if (c === ']') square = Math.max(0, square - 1);
    if ((c === ',' && !round && !square) || c === '\n') {
      if (i < caret) begin = i + 1; else { end = i; break; }
    }
  }
  while (begin < end && /\s/.test(source[begin])) begin++;
  while (end > begin && /\s/.test(source[end - 1])) end--;
  let tag = source.slice(begin, end);
  if (!tag || tag[0] === '<' || tag[0] === '[') return null;
  let weight = 1;
  const match = /^\((.*):\s*([0-9]+(?:\.[0-9]+)?)\s*\)$/.exec(tag);
  if (match) { tag = match[1]; weight = Number(match[2]); }
  else if (tag[0] === '(' && tag.endsWith(')')) { tag = tag.slice(1, -1); weight = 1.1; }
  if (!direction) return { begin, end, text: tag };
  weight = Math.min(Math.max(Math.round((weight + direction * 0.1) * 10) / 10, 0.1), 3);
  return { begin, end, text: `(${tag}:${weight.toFixed(1)})` };
}

// insertText keeps the browser's undo history and fires the input event.
function replaceRange(el: HTMLTextAreaElement, begin: number, end: number, text: string) {
  el.focus();
  el.setSelectionRange(begin, end);
  document.execCommand('insertText', false, text);
}

export function PromptEditor({ promptKey, value, suggest }: { promptKey: string; value: string; suggest: GenerateState['suggest'] }) {
  const ref = useRef<HTMLTextAreaElement>(null);
  const seq = useRef(Date.now() % 1000000);
  const asked = useRef(false);
  const [open, setOpen] = useState(false);
  const [index, setIndex] = useState(0);
  const list = open && suggest && suggest.seq === seq.current ? suggest : null;

  const ask = () => {
    const el = ref.current;
    if (!el) return;
    const prefix = el.selectionStart === el.selectionEnd ? el.value.slice(0, el.selectionStart) : '';
    const wanted = prefix.includes('$') && prefix.length <= 65536;
    setOpen(wanted);
    setIndex(0);
    if (!wanted && !asked.current) return;
    asked.current = wanted;
    send({ type: 'gen.suggest', key: promptKey, value: wanted ? prefix : '', seq: ++seq.current });
  };
  const accept = (name: string) => {
    const el = ref.current;
    if (!el || !list) return;
    const caret = el.selectionStart;
    setOpen(false);
    replaceRange(el, list.begin, el.value[caret] === '$' ? caret + 1 : caret, `$${name}$`);
    setOpen(false);
  };
  const weigh = (direction: number) => {
    const el = ref.current;
    const tag = el && weightedTag(el.value, el.selectionStart, direction);
    if (!el || !tag) return;
    replaceRange(el, tag.begin, tag.end, tag.text);
    el.setSelectionRange(tag.begin, tag.begin + tag.text.length);
  };
  const key = (e: KeyboardEvent<HTMLTextAreaElement>) => {
    if (e.nativeEvent.isComposing) return;
    if (e.ctrlKey && (e.key === 'ArrowUp' || e.key === 'ArrowDown')) { e.preventDefault(); weigh(e.key === 'ArrowUp' ? 1 : -1); return; }
    if (!list || e.ctrlKey || e.shiftKey) return;
    if (e.key === 'Escape') { e.preventDefault(); setOpen(false); }
    else if (e.key === 'Enter') { e.preventDefault(); accept(list.names[Math.min(index, list.names.length - 1)]); }
    else if (e.key === 'ArrowUp' || e.key === 'ArrowDown') {
      e.preventDefault();
      setIndex(i => Math.min(Math.max(i + (e.key === 'ArrowUp' ? -1 : 1), 0), list.names.length - 1));
    }
  };
  return (
    <div className="prompt main">
      <div className="prompt-head" onMouseDown={e => e.preventDefault()}>
        <h3>프롬프트</h3>
        <button title="태그 가중치 -0.1 (Ctrl+↓)" onClick={() => weigh(-1)}>가중치 −</button>
        <button title="태그 가중치 +0.1 (Ctrl+↑)" onClick={() => weigh(1)}>가중치 +</button>
        <button title="태그 가중치 초기화" onClick={() => weigh(0)}>초기화</button>
      </div>
      <PromptArea area={ref} label="프롬프트" value={value} onCaret={ask} onKey={key} onBlur={() => setOpen(false)}
        onText={text => send({ type: 'gen.prompt', key: promptKey, value: text })} />
      {list && (
        <div className="suggest" role="listbox" onMouseDown={e => e.preventDefault()}>
          {list.names.map((name, i) => <button key={name} className={i === index ? 'on' : ''} onClick={() => accept(name)}>{name}</button>)}
        </div>
      )}
    </div>
  );
}
