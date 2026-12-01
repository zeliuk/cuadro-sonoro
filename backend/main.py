"""HTTP API for frame-scoped configuration and imports."""
import os
import secrets
import time
import json
import re
import threading
import logging
from urllib.parse import quote, urlencode, urlparse
from urllib.request import Request, urlopen

from fastapi import Depends, FastAPI, HTTPException
from fastapi.middleware.cors import CORSMiddleware
from fastapi.security import HTTPAuthorizationCredentials, HTTPBearer

from .config import ACTIVE, MAX_DURATION
from .identity import frame_key_for
from .lifecycle import lifespan
from .media import delete_orphaned_media
from .models import DecorativeImage, Import, Search, Station, StationSaved, StationSearch
from .home_media import HomeImageError, HomeImageStorageError, store_home_image
from .station_media import StationLogoError, store_station_logo
from .state import store


app = FastAPI(
    title='Sonoro API',
    version='0.3.0',
    description='API experimental de Sonoro. El identificador del cuadro viaja como Bearer y deriva un ámbito SHA-256; no autentica ni autoriza usuarios. La configuración publicada y los medios tienen lectura directa por URL conocida.',
    lifespan=lifespan,
)
origins = [x.strip() for x in os.getenv('ALLOWED_ORIGINS', 'http://localhost:5173,http://127.0.0.1:5173').split(',') if x.strip()]
origin_regex = os.getenv('ALLOWED_ORIGIN_REGEX') or None
app.add_middleware(CORSMiddleware, allow_origins=origins, allow_origin_regex=origin_regex, allow_methods=['GET', 'POST', 'DELETE'], allow_headers=['Authorization', 'Content-Type'])
security = HTTPBearer(auto_error=False, description='Identificador público del cuadro (1–128 caracteres ASCII; no es una credencial).')
search_lock = threading.Lock()
import_lock = threading.Lock()
last_import_at = 0.0
logger = logging.getLogger('uvicorn.error')


def identify_frame(credentials: HTTPAuthorizationCredentials | None = Depends(security)):
    if not credentials:
        raise HTTPException(401, 'Falta el identificador del cuadro.')
    try:
        return frame_key_for(credentials.credentials)
    except ValueError:
        raise HTTPException(401, 'El identificador del cuadro no es válido.') from None


@app.get('/health')
def health():
    return {'ok': True, 'storage_configured': bool(os.getenv('FIREBASE_STORAGE_BUCKET')), 'durable_state': store.cloud}


def search_youtube(artist, title, max_duration):
    """Return flat YouTube candidates; audio is prepared by RapidAPI after selection."""
    import yt_dlp

    query = f'{artist} {title} official audio'
    options = {
        'quiet': True, 'no_warnings': True, 'extract_flat': 'in_playlist',
        'skip_download': True, 'socket_timeout': 20, 'retries': 1,
    }
    with yt_dlp.YoutubeDL(options) as ydl:
        result = ydl.extract_info('ytsearch5:' + query, download=False)
    candidates = []
    for item in (result or {}).get('entries') or []:
        video_id = item.get('id') or ''
        raw_duration = item.get('duration')
        try:
            duration = int(raw_duration) if raw_duration is not None else None
        except (TypeError, ValueError, OverflowError):
            duration = None
        if (not re.fullmatch(r'[A-Za-z0-9_-]{11}', video_id)
                or item.get('is_live') or item.get('live_status') in {'is_live', 'is_upcoming'}
                or (duration is not None and duration > max_duration)):
            continue
        candidates.append({
            'id': video_id,
            'title': (item.get('title') or 'Sin título')[:200],
            'artist': (item.get('channel') or item.get('uploader') or artist)[:200],
            'duration': duration,
            'image': f'https://i.ytimg.com/vi/{video_id}/mqdefault.jpg',
        })
    return candidates[:5]


@app.post('/search', responses={401: {'description': 'Identificador ausente o no válido.'}, 502: {'description': 'Falló la búsqueda en YouTube.'}})
def search(body: Search, _frame_key: str = Depends(identify_frame)):
    try:
        with search_lock:
            return {'results': search_youtube(body.artist, body.title, MAX_DURATION)}
    except Exception:
        raise HTTPException(502, 'No se pudo buscar en YouTube. Vuelve a intentarlo.') from None


@app.post('/stations/search', responses={401: {'description': 'Identificador ausente o no válido.'}, 502: {'description': 'Radio Browser no está disponible.'}})
def search_stations(body: StationSearch, _frame_key: str = Depends(identify_frame)):
    """Proxy acotado al directorio; no consulta ni descarga las URL devueltas."""
    params = {'name': body.name.strip(), 'hidebroken': 'true', 'limit': '12', 'order': 'clickcount', 'reverse': 'true'}
    if body.country and body.country.strip():
        params['country'] = body.country.strip()
    request = Request(
        'https://all.api.radio-browser.info/json/stations/search?' + urlencode(params),
        headers={'User-Agent': 'CuadroSonoro/0.1 (Radio Browser station search)', 'Accept': 'application/json'},
    )
    try:
        with urlopen(request, timeout=12) as response:
            rows = json.loads(response.read())
        results = []
        for row in rows:
            stream = row.get('url_resolved') or row.get('url')
            parsed = urlparse(stream or '')
            if not row.get('name') or parsed.scheme != 'https' or not parsed.hostname or parsed.username or parsed.password:
                continue
            results.append({
                'stationuuid': row.get('stationuuid'), 'name': row['name'][:100],
                'country': row.get('country') or '', 'url': stream[:1000],
                'favicon': row.get('favicon') or None,
                'homepage': row.get('homepage') or None,
                'codec': row.get('codec') or '', 'bitrate': row.get('bitrate') or 0,
            })
        return {'results': results}
    except Exception:
        raise HTTPException(502, 'No se pudo consultar Radio Browser. Vuelve a intentarlo más tarde.') from None


@app.post('/imports', status_code=202, responses={401: {'description': 'Identificador ausente o no válido.'}, 409: {'description': 'El cuadro ya tiene una importación activa.'}, 429: {'description': 'Límite global de frecuencia o concurrencia.'}, 503: {'description': 'Falta RAPIDAPI_KEY, RAPIDAPI_USERNAME o Firebase Storage.'}})
def create_import(body: Import, frame_key: str = Depends(identify_frame)):
    global last_import_at
    if not os.getenv('RAPIDAPI_KEY', '').strip():
        raise HTTPException(503, 'Configura RAPIDAPI_KEY en el backend antes de importar.')
    if not os.getenv('RAPIDAPI_USERNAME', '').strip():
        raise HTTPException(503, 'Configura RAPIDAPI_USERNAME en el backend antes de importar.')
    if any(j['status'] in ACTIVE for j in store.read(frame_key)['jobs'].values()):
        raise HTTPException(409, 'Este cuadro ya tiene una importación en curso.')
    if not os.getenv('FIREBASE_STORAGE_BUCKET'):
        raise HTTPException(503, 'Configura Firebase Storage antes de importar.')
    with import_lock:
        now = time.monotonic()
        cooldown = float(os.getenv('IMPORT_MIN_INTERVAL_SECONDS', '10'))
        if now - last_import_at < cooldown:
            raise HTTPException(429, 'Importación limitada temporalmente; espera antes de generar otra ejecución.')
        last_import_at = now
    total_active = sum(j['status'] in ACTIVE for frame in store.read_all().values() for j in frame['jobs'].values())
    if total_active >= int(os.getenv('IMPORT_MAX_ACTIVE', '1')):
        raise HTTPException(429, 'Se alcanzó el límite global de importaciones. Inténtalo más tarde.')
    job = {**body.model_dump(), 'id': secrets.token_hex(12), 'status': 'queued', 'percent': None, 'message': 'Esperando turno', 'created_at': time.time()}
    def add(state):
        if any(j['status'] in ACTIVE for j in state['jobs'].values()):
            raise HTTPException(409, 'Este cuadro ya tiene una importación en curso.')
        # Keep state bounded. A slot replacement preserves the previous track until success.
        finished = sorted((j for j in state['jobs'].values() if j['status'] not in ACTIVE), key=lambda j: j['created_at'])
        for old in finished[:-30]:
            del state['jobs'][old['id']]
        state['jobs'][job['id']] = job
    store.mutate(frame_key, add)
    return job


@app.get('/state', responses={401: {'description': 'Identificador ausente o no válido.'}})
def state(frame_key: str = Depends(identify_frame)):
    return store.ensure(frame_key)


@app.post('/home-image', responses={401: {'description': 'Identificador ausente o no válido.'}, 422: {'description': 'Imagen no válida.'}, 503: {'description': 'Firebase Storage no está configurado.'}})
def save_home_image(body: DecorativeImage, frame_key: str = Depends(identify_frame)):
    try:
        image_key, image_url = store_home_image(frame_key, body.image_data)
    except HomeImageError as exc:
        status = 503 if isinstance(exc, HomeImageStorageError) or 'Storage no está configurado' in str(exc) else 422
        raise HTTPException(status, str(exc)) from None
    try:
        store.mutate(frame_key, lambda current: current.update(home_image={'image_key': image_key, 'image_url': image_url}))
    except Exception:
        try:
            from firebase_admin import storage
            from .firebase_client import firebase
            storage.bucket(app=firebase()).blob(image_key).delete()
        except Exception:
            logger.warning('home_image result=orphan_cleanup_pending')
        raise
    try:
        cleanup = delete_orphaned_media(frame_key, store.read(frame_key))
    except Exception:
        cleanup = {'deleted_objects': 0, 'cleanup_pending': True}
    return {'ok': True, 'home_image': {'image_key': image_key, 'image_url': image_url}, **cleanup}


@app.delete('/home-image', responses={401: {'description': 'Identificador ausente o no válido.'}})
def delete_home_image(frame_key: str = Depends(identify_frame)):
    store.mutate(frame_key, lambda current: current.pop('home_image', None))
    try:
        cleanup = delete_orphaned_media(frame_key, store.read(frame_key))
    except Exception:
        cleanup = {'deleted_objects': 0, 'cleanup_pending': True}
    return {'ok': True, **cleanup}


@app.post('/jobs/{job_id}/cancel', responses={401: {'description': 'Identificador ausente o no válido.'}, 404: {'description': 'Tarea no encontrada en este cuadro.'}})
def cancel(job_id: str, frame_key: str = Depends(identify_frame)):
    job = store.read(frame_key)['jobs'].get(job_id)
    if not job:
        raise HTTPException(404, 'Tarea no encontrada.')
    if job['status'] in ACTIVE:
        def cancel_job(state):
            current = state['jobs'].get(job_id)
            if current and current['status'] in ACTIVE:
                current.update(status='cancelled', percent=None, message='Importación cancelada', updated_at=time.time())
                current.pop('execution_id', None)
        store.mutate(frame_key, cancel_job)
    return {'ok': True}


@app.post('/stations', response_model=StationSaved, responses={401: {'description': 'Identificador ausente o no válido.'}, 409: {'description': 'El cuadro ya tiene una importación activa.'}})
def station(body: Station, frame_key: str = Depends(identify_frame)):
    parsed = urlparse(body.url)
    # Never fetch the stream URL; only the separate favicon has bounded image processing.
    if parsed.scheme != 'https' or not parsed.hostname or parsed.username or parsed.password:
        raise HTTPException(422, 'Utiliza una URL HTTPS directa de streaming.')
    if any(job.get('status') in ACTIVE for job in store.read(frame_key)['jobs'].values()):
        raise HTTPException(409, 'Este cuadro tiene una importación en curso.')
    station_id = secrets.token_hex(12)
    logo_key = None
    logo_url = body.favicon
    logo_normalized = None
    logo_warning = None
    if body.logo_data or body.favicon:
        try:
            logo_key, logo_url = store_station_logo(
                frame_key, station_id,
                source_url=None if body.logo_data else body.favicon,
                source_data=body.logo_data,
            )
            logo_normalized = True
        except Exception as exc:
            # Keep saving a valid station even when its optional logo is unavailable.
            logo_warning = str(exc) if isinstance(exc, StationLogoError) else 'No se pudo procesar el logo por un error temporal.'
            logger.warning('station_logo result=original_fallback reason=%s', logo_warning)
            logo_normalized = False

    def add(state):
        if any(j['status'] in ACTIVE for j in state['jobs'].values()):
            raise HTTPException(409, 'Este cuadro tiene una importación en curso.')
        state['slots']['slot-' + str(body.slot)] = {
            'id': station_id, 'kind': 'station', 'title': body.title,
            'artist': 'Radio en directo', 'url': body.url,
            **{key: value for key, value in body.model_dump(exclude={'slot', 'title', 'url', 'favicon', 'logo_data'}).items() if value},
            **({'favicon': logo_url} if logo_url else {}),
            **({'favicon_key': logo_key} if logo_key else {}),
        }
    try:
        store.mutate(frame_key, add)
    except Exception:
        if logo_key:
            try:
                from firebase_admin import storage
                from .firebase_client import firebase
                storage.bucket(app=firebase()).blob(logo_key).delete()
            except Exception:
                logger.warning('station_logo result=orphan_cleanup_pending')
        raise
    try:
        cleanup = delete_orphaned_media(frame_key, store.read(frame_key))
        return {'ok': True, 'logo_normalized': logo_normalized,
                'logo_warning': logo_warning, **cleanup}
    except Exception:
        return {'ok': True, 'logo_normalized': logo_normalized,
                'logo_warning': logo_warning,
                'deleted_objects': 0, 'cleanup_pending': True}


@app.delete('/slots/{slot}', responses={401: {'description': 'Identificador ausente o no válido.'}})
def delete_slot(slot: int, frame_key: str = Depends(identify_frame)):
    if slot not in range(3):
        raise HTTPException(422, 'Espacio no válido.')
    def remove(state):
        for job in state['jobs'].values():
            if job['slot'] == slot:
                if job['status'] in ACTIVE:
                    job.update(status='cancelled', message='Espacio vaciado', percent=None, updated_at=time.time())
                    job.pop('execution_id', None)
        state['slots'].pop('slot-' + str(slot), None)
    store.mutate(frame_key, remove)
    try:
        cleanup = delete_orphaned_media(frame_key, store.read(frame_key))
        return {'ok': True, **cleanup}
    except Exception:
        return {'ok': True, 'deleted_objects': 0, 'cleanup_pending': True}


@app.get('/media/{slot}', responses={401: {'description': 'Identificador ausente o no válido.'}, 404: {'description': 'Hueco vacío en este cuadro.'}, 503: {'description': 'Firebase Storage no está configurado.'}})
def media(slot: int, frame_key: str = Depends(identify_frame)):
    track = store.read(frame_key)['slots'].get('slot-' + str(slot))
    if not track:
        raise HTTPException(404, 'Espacio vacío.')
    if track['kind'] == 'station':
        return {'audio_url': track['url'], 'image_url': None}
    bucket = os.getenv('FIREBASE_STORAGE_BUCKET', '').strip()
    if not bucket:
        raise HTTPException(503, 'Configura Firebase Storage antes de obtener enlaces de medios.')
    def public_url(key):
        if not key:
            return None
        return f'https://firebasestorage.googleapis.com/v0/b/{quote(bucket, safe="")}/o/{quote(key, safe="")}?alt=media'
    return {'audio_url': public_url(track['audio_key']), 'image_url': public_url(track.get('image_key'))}
