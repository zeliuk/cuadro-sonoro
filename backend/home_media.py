"""Normalize and store a user-selected image for the device's idle screen."""
import base64
import io
import os
import re
from urllib.parse import quote

from .station_media import MAX_SOURCE_DIMENSION, MAX_SOURCE_PIXELS, StationLogoError, _rasterize_svg


class HomeImageError(ValueError):
    pass


class HomeImageStorageError(HomeImageError):
    pass


def normalize_home_image(data_uri):
    from PIL import Image, ImageOps

    match = re.fullmatch(r'data:image/(?:png|jpeg|webp|gif|svg\+xml);base64,([A-Za-z0-9+/=]+)', data_uri or '')
    if not match:
        raise HomeImageError('Elige una imagen PNG, JPEG, WebP, GIF o SVG.')
    try:
        content = base64.b64decode(match.group(1), validate=True)
    except ValueError:
        raise HomeImageError('No se pudo leer la imagen.') from None
    if not content or len(content) > 8 * 1024 * 1024:
        raise HomeImageError('La imagen debe ocupar como máximo 8 MiB.')
    prefix = content[:4096].lstrip(b'\xef\xbb\xbf \t\r\n').lower()
    if prefix.startswith(b'<') and b'<svg' in prefix:
        try:
            content = _rasterize_svg(content)
        except StationLogoError as exc:
            raise HomeImageError(str(exc)) from None
    try:
        with Image.open(io.BytesIO(content)) as source:
            width, height = source.size
            if (width <= 0 or height <= 0 or width > MAX_SOURCE_DIMENSION or
                    height > MAX_SOURCE_DIMENSION or width * height > MAX_SOURCE_PIXELS):
                raise HomeImageError('Las dimensiones de la imagen superan el límite permitido.')
            source.seek(0)
            image = ImageOps.exif_transpose(source).convert('RGB')
            # The display is square; center-crop to fill it without distortion.
            image = ImageOps.fit(image, (480, 480), method=Image.Resampling.LANCZOS, centering=(0.5, 0.5))
            output = io.BytesIO()
            # ESP-IDF's pinned esp_jpeg decoder accepts baseline JPEG, not progressive.
            image.save(output, format='JPEG', quality=86, optimize=True, progressive=False)
            return output.getvalue()
    except HomeImageError:
        raise
    except Exception:
        raise HomeImageError('El formato de la imagen no se pudo convertir.') from None


def store_home_image(frame_key, data_uri):
    from firebase_admin import storage
    from .firebase_client import firebase

    bucket_name = os.getenv('FIREBASE_STORAGE_BUCKET', '').strip()
    if not bucket_name:
        raise HomeImageError('Firebase Storage no está configurado.')
    data = normalize_home_image(data_uri)
    import secrets
    key = f'private/frames/{frame_key}/home/{secrets.token_hex(12)}.jpg'
    blob = None
    try:
        bucket = storage.bucket(app=firebase())
        blob = bucket.blob(key)
        blob.cache_control = 'public,max-age=31536000,immutable'
        blob.upload_from_string(data, content_type='image/jpeg')
    except Exception:
        if blob is not None:
            try:
                blob.delete()
            except Exception:
                pass
        raise HomeImageStorageError('No se pudo guardar la imagen en Firebase Storage.') from None
    url = f'https://firebasestorage.googleapis.com/v0/b/{quote(bucket_name, safe="")}/o/{quote(key, safe="")}?alt=media'
    return key, url
