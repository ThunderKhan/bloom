import array
import json
import subprocess

for audio in (False, True):
    path = 'cases/mix.mp4' if audio else 'cases/screen.mp4'
    info = json.loads(subprocess.check_output([
        'ffprobe', '-v', 'error', '-show_streams', '-show_format', '-of', 'json', path]))
    streams = info['streams']
    assert sorted(s['codec_name'] for s in streams) == (['aac', 'h264'] if audio else ['h264'])
    video = next(s for s in streams if s['codec_name'] == 'h264')
    assert (video['width'], video['height'], video['r_frame_rate']) == (1920, 1080, '30/1')
    assert abs(float(video['duration']) - 4) <= 1/30
    assert abs(float(info['format']['duration']) - 4) <= 1/30
    assert video['color_space'] == 'bt709' and video['color_range'] == 'tv'
    decode = ['ffmpeg', '-v', 'error', '-xerror', '-i', path]
    frames = subprocess.check_output(decode + [
        '-an', '-vf', 'crop=2:2:960:540,extractplanes=y,crop=1:1:0:0', '-pix_fmt', 'gray', '-fps_mode', 'passthrough', '-f', 'rawvideo', '-'])
    print(video.get('color_range'), video.get('color_space'), path, len(frames), frames[0], frames[-1], info['format']['duration'])
    assert len(frames) == 120
    assert all(abs(value - (16 + (30+i)*219/255)) <= 6 for i, value in enumerate(frames))
    if audio:
        track = next(s for s in streams if s['codec_name'] == 'aac')
        assert track['channels'] == 2 and track['sample_rate'] == '48000'
        pcm = array.array('h', subprocess.check_output(decode + ['-vn', '-f', 's16le', '-']))
        print('decoded samples per channel', len(pcm)//2)
        assert 192000 <= len(pcm)//2 <= 193600
        left, right = pcm[::2], pcm[1::2]
        def active(channel):
            return [i for i, value in enumerate(channel) if abs(value) > 8000]
        a, b = active(left), active(right)
        print('audible sample limits', a[0], a[-1], b[0], b[-1])
        assert a[0] <= 1600 and abs(a[-1] - 96000) <= 1600
        assert abs(b[0] - 96000) <= 1600 and abs(b[-1] - 192000) <= 1600
        assert max(map(abs, left[98000:])) < 1000 and max(map(abs, right[:94000])) < 1000
