"""SNUWPRINT 개발용 서버: 목(mock) 엔진으로 /print3d API 만 띄운다. 클라이언트 통합 테스트와 GPU 없는 개발에 쓴다.
사용: py -3.12 print3d_dev_server.py <포트> <저장폴더>"""
import asyncio,os,sys
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import AsyncMock,patch
SERVER=Path(__file__).resolve().parents[3]/'server'
sys.path.insert(0,str(SERVER/'.dev-deps'));sys.path.insert(0,str(SERVER/'src'))
port=int(sys.argv[1]);folder=sys.argv[2]
os.environ.update({'PRINT3D_DIR':folder,'PRINT3D_ENGINE':'mock','PRINT3D_MOCK_DELAY':os.environ.get('PRINT3D_MOCK_DELAY','0.15'),'PRINT3D_USE_GPU_LOCK':'1'})
import uvicorn
from fastapi import FastAPI
from snuwserver import print3d_api
with patch('snuwserver.key_policy.allowed_modes',lambda key,path:['standard']),patch('snuwserver.content_guard.check_safe_image',AsyncMock()):
    app=FastAPI()
    last_job={'body':b''}
    @app.middleware('http')
    async def require_key(request,call_next):
        from fastapi.responses import JSONResponse
        if request.headers.get('X-API-Key')!='print3d-test-key':return JSONResponse({'detail':'Unauthorized'},401)
        # 생성 화면 시험: 요청 본문만 기록하고 실제 생성은 하지 않는다.
        if request.method=='POST' and request.url.path=='/jobs':
            last_job['body']=await request.body();return JSONResponse({'detail':'test server'},503)
        if request.url.path=='/test/last-job':
            from fastapi.responses import PlainTextResponse
            return PlainTextResponse(last_job['body'].decode('utf-8','replace'))
        return await call_next(request)
    print3d_api.install(app,SimpleNamespace(gpu_lock=asyncio.Lock()),None)
    uvicorn.run(app,host='127.0.0.1',port=port,log_level='warning')
