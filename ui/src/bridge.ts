// Messages between the React UI and the C++ core (src/native/web_print3d.hpp).
export type Job = {
  id: string; name: string; state: 'queued' | 'running' | 'done' | 'error' | 'cancelled' | string;
  stageLabel: string; progress: number; seconds: number; queue: number; detail: number; faces: number;
  bytes: number; error: string; local: boolean; thumb: boolean;
};

export type Print3dState = {
  type: 'state';
  signedIn: boolean; support: number; serverNote: string; note: string;
  input: { version: number; name: string } | null;
  detail: number; faces: number; seedMode: 'random' | 'fixed'; seed: number;
  submitting: boolean; refreshing: boolean; selected: string; jobs: Job[];
};

export type GenerateState = {
  type: 'generate'; signedIn: boolean; scope: string; sectionsOpen: boolean; tab: number; tabs: string[];
  prompt: string; negative: string; promptError: string; profile: string; profiles: string[];
  pixel: boolean; pixelWidth: string; pixelHeight: string; pixelSizes: string[]; mode: string;
  width: string; height: string; seed: string; count: string; hardcore: boolean;
  suggest: { seq: number; begin: number; names: string[] } | null;
  layout: { editor: number; gallery: number; thumb: number; center: boolean };
  busy: boolean; cancelling: boolean; queued: number; repair: boolean; progress: number; status: string; notice: string;
  gallery: {
    revision: number; count: number; selected: number; name: string; width: number; height: number; bytes: number;
    all: boolean; canAll: boolean; scanning: boolean; examined: number; warning: string; search: string;
    groups: { name: string; count: number }[];
  };
};

type GenerateCommand =
  | { type: 'gen.generate' | 'gen.stop' | 'gen.sections' | 'gen.seedMenu' | 'gen.export' | 'gen.folder' | 'gen.download' | 'gen.open' | 'gen.delete' | 'gen.mode3d' | 'gen.details' | 'gen.classic' | 'gen.tools' }
  | { type: 'gen.suggest'; key: string; value: string; seq: number }
  | { type: 'gen.layout'; editor?: number; gallery?: number; thumb?: number; center?: boolean }
  | { type: 'gen.prompt' | 'gen.negative'; key: string; value: string }
  | { type: 'gen.param'; key: 'workflow_profile' | 'render_mode' | 'pixel_width' | 'pixel_height' | 'seed' | 'count'; value: string }
  | { type: 'gen.tab'; index: number }
  | { type: 'gen.select'; revision: number; index: number; open?: boolean; menu?: boolean }
  | { type: 'gen.step'; delta: number }
  | { type: 'gen.scope'; all: boolean }
  | { type: 'gen.search'; value: string };

type Command =
  | GenerateCommand
  | { type: 'ready' | 'chooseInput' | 'clearInput' | 'submit' | 'refresh' | 'settings' | 'mode2d' }
  | { type: 'set'; key: 'detail' | 'faces' | 'seedMode' | 'seed'; value: string }
  | { type: 'select' | 'cancel' | 'delete' | 'save' | 'openFolder'; id: string }
  | { type: 'dropInput'; name: string; data: string };

type Host = {
  postMessage(message: unknown): void;
  addEventListener(type: 'message', listener: (event: MessageEvent) => void): void;
  removeEventListener(type: 'message', listener: (event: MessageEvent) => void): void;
};

const host = (window as unknown as { chrome?: { webview?: Host } }).chrome?.webview;

export const send = (command: Command) => host?.postMessage(command);

export function listen(onState: (state: Print3dState | GenerateState) => void) {
  const handle = (event: MessageEvent) => { if (event.data?.type === 'state' || event.data?.type === 'generate') onState(event.data); };
  host?.addEventListener('message', handle);
  send({ type: 'ready' });
  return () => host?.removeEventListener('message', handle);
}
