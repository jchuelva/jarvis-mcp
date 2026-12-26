import unittest
from datetime import datetime, timezone
from update_streaming_films import parse, SECTIONS

def fixture():
    return ''.join(f'<div id="{i}"><article class="tab-item"><div class="tab-item-estreno"><time datetime="2026-12-24T01:00:00+01:00">24/12/2026</time></div><h3><a href="/peliculas/film-{n}">Film &amp; {n}</a></h3></article><article class="tab-item"><h3><a href="/peliculas/undated-{n}">Sin fecha</a></h3><pubDate>25/12/2026</pubDate></article></div>' for n,i in enumerate(SECTIONS))
class Tests(unittest.TestCase):
    def test_dates(self):
        d=parse(fixture(),datetime(2026,12,26,tzinfo=timezone.utc));self.assertEqual(len(d['events']),5);self.assertEqual(d['from'],'2026-12-21');self.assertEqual(d['through'],'2027-01-03');self.assertTrue(all(x['date']=='2026-12-24' and x['title'].startswith('Film &') for x in d['events']));self.assertEqual(d['coverage']['Netflix']['undated'],1)
    def test_bad_source(self):
        with self.assertRaises(ValueError):parse('<html>no cards</html>',datetime.now(timezone.utc))
if __name__=='__main__':unittest.main()
