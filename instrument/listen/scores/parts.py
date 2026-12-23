import own
import rig_score


def takes():
    for score in rig_score.pieces():
        played = {4 if verb == 'hit' else track for _, _, verb, track, _, _ in score.events if verb in ('on', 'hit')}
        for track, part in enumerate(('bass', 'lead', 'stab', 'pad', 'drums')):
            if track in played:
                take = own.played(score, 32, 48, f'{score.name}-{part}', track)
                take.keep = True
                yield take
