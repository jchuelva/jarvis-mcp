from datetime import datetime, timezone
from update_streaming import collect, entries
import unittest
class TestStreaming(unittest.TestCase):
    def test_scope_and_dates(self):
        calls=[]
        def fixture(day):
            calls.append(day.isoformat())
            def ep(i,provider,season=1,number=1,country=None):
                return {'id':i,'airdate':day.isoformat(),'season':season,'number':number,'type':'regular', '_embedded':{'show':{'id':i,'name':f'Serie {i}','webChannel':{'name':provider,'country':{'code':country} if country else None}}}}
            if len(calls)>1:return []
            return [ep(1,'Netflix'),ep(2,'Max',2,country='ES'),ep(3,'Peacock',country='US'),ep(4,'Disney+',number=2),ep(5,'Netflix',country='JP'), ep(6,'Unknown')]
        d=collect(datetime(2026,12,26,20,tzinfo=timezone.utc),fixture)
        self.assertEqual(len(calls),14);self.assertEqual(d['from'],'2026-12-21');self.assertEqual(d['through'],'2027-01-03');self.assertEqual(len(d['events']),3)
        m={e['episode_id']:e for e in d['events']};self.assertEqual(m[1]['territory'],'international_unverified');self.assertEqual(m[2]['kind'],'new_season');self.assertEqual(m[3]['territory'],'US')
    def test_failed_day(self):
        def fail(day):raise OSError('unavailable')
        with self.assertRaises(OSError):collect(datetime.now(timezone.utc),fail)
if __name__=='__main__':unittest.main()
