"""Read back the synthetic recorder output only. No screen or devices."""
import json
import pathlib
import sys
import wave

root = pathlib.Path(sys.argv[1]) / 'F1.bloom'
read = lambda p: json.loads(p.read_bytes())
journal = [json.loads(line) for line in (root/'commits.jsonl').read_bytes().splitlines()]
assert read(root/'complete.json') == dict(seq=1, durationUs=6000000)
assert len(journal) == 2
events = []
for seq, (row, start, end) in enumerate(zip(journal, [0, 2000000], [2000000, 6000000])):
    group = root/'groups'/str(seq)
    assert row['seq'] == seq and row['startUs'] == start and row['endUs'] == end
    assert row['files'] == [dict(trackId=i, bytes=(group/name).stat().st_size)
                            for i, name in enumerate(['screen.mp4','camera.mp4','mic.wav','mix.wav'],1)]
    events.extend(json.loads(line) for line in (group/'events.jsonl').read_bytes().splitlines())
    for name in ('mic','mix'):
        with wave.open(str(group/(name+'.wav')), 'rb') as wav:
            assert wav.getnframes() == (end-start)*48//1000
            assert wav.getnchannels() == 2 and wav.getframerate() == 48000
            assert wav.readframes(2)[4:] == (b'\x01\0\x01\0' if name=='mic' else b'\0\0\xff\xff')
assert [(e['tUs'],e['kind'],e['payload']) for e in events] == [
    (0,'scene','bubble'), (500000,'scene','presenter'), (1000000,'scene','screen'),
    (2000000,'scene','split'), (3000000,'focus',[0.5,0.5]), (4000000,'click',[0.25,0.25])]
print('Verified 2s + 4s groups, 288000 stereo pairs per endpoint, four scenes and focus events')

