import importlib.util
import sqlite3
import unittest
from pathlib import Path

path = Path(__file__).resolve().parents[2] / "scripts" / "analyze_os4_glass_trace.py"
spec = importlib.util.spec_from_file_location("glass_trace", path)
glass_trace = importlib.util.module_from_spec(spec)
spec.loader.exec_module(glass_trace)


class TraceAnalysisTest(unittest.TestCase):
    def setUp(self):
        self.db = sqlite3.connect(":memory:")
        self.db.executescript("""
            CREATE TABLE trace_bounds(start_ts,end_ts);
            INSERT INTO trace_bounds VALUES (0,1000000000);
            CREATE TABLE process(upid,pid,name);
            INSERT INTO process VALUES(1,111,'com.miui.home'),(2,222,'surfaceflinger'),(3,333,'other');
            CREATE TABLE actual_frame_timeline_slice(ts,dur,upid,layer_name,surface_frame_token,
                display_frame_token,present_type,jank_type);
            INSERT INTO actual_frame_timeline_slice VALUES
                (100000000,10000000,1,'home',10,100,'On-time Present','None'),
                (101000000,15000000,1,'home',10,100,'On-time Present','None'),
                (120000000,20000000,1,'home',11,101,'Late Present','App deadline missed'),
                (140000000,10000000,1,'home',12,102,'Dropped Frame','Unknown'),
                (150000000,20000000,1,'another-layer',20,101,'Late Present','None'),
                (100000000,16000000,2,NULL,NULL,100,'On-time Present','None'),
                (120000000,16000000,2,NULL,NULL,101,'On-time Present','None'),
                (140000000,16000000,2,NULL,NULL,102,'On-time Present','None');
            CREATE TABLE thread(utid,upid,name,tid);
            INSERT INTO thread VALUES(11,1,'raster',555),(22,2,'sf',666),(33,3,'raster',777);
            CREATE TABLE sched(ts,dur,utid);
            INSERT INTO sched VALUES(0,200000000,11),(0,200000000,22),(0,100000000,33);
            CREATE TABLE thread_track(id,utid);
            INSERT INTO thread_track VALUES(9,11),(10,22);
            CREATE TABLE slice(ts,dur,name,track_id);
            INSERT INTO slice VALUES
                (120000000,1000000,'Canvas::AcquireGlassBlurTextures',9),
                (125000000,3000000,'Canvas::saveLayer [bounds]',9),
                (150000000,1000000,'DrawHyperMaterial::BothCacheHit',9),
                (120000000,1000000,'Canvas::AcquireGlassBlurTextures',10);
            CREATE TABLE counter_track(id,name);
            INSERT INTO counter_track VALUES(12,'Cv.SaveLayerCnt'),(13,'Cv.SaveLayerCnt'),(14,'Cv.HyperMatCnt');
            CREATE TABLE thread_counter_track(id,utid);
            INSERT INTO thread_counter_track VALUES(12,11),(13,22);
            CREATE TABLE process_counter_track(id,upid);
            INSERT INTO process_counter_track VALUES(14,1);
            CREATE TABLE counter(track_id,ts,value);
            INSERT INTO counter VALUES(12,120000000,5),(12,130000000,6),
                (13,120000000,80),(14,120000000,7);
            CREATE TABLE gpu_slice(track_id,ts,dur,name);
            INSERT INTO gpu_slice VALUES(8,110000000,20000000,'A'),(8,120000000,20000000,'B'),
                (99,100000000,100000000,'foreign');
        """)

    def tearDown(self):
        self.db.close()

    def test_scope_and_units(self):
        r=glass_trace.analyze(self.db,"com.miui.home",100,200,[8])
        home = next(x for x in r["frame_timeline_by_layer"] if x["layer"]=="home")
        self.assertEqual(home["frame_rows"],4)
        self.assertEqual(home["unique_app_frame_tokens"],3)
        self.assertEqual(home["app_frame_duration_ms"]["p95"],20)
        self.assertEqual(home["matched_display_tokens"],2)
        self.assertEqual(home["matched_display_end_interval_ms"]["p50"],20)
        self.assertEqual(home["jank_type_rows"]["App deadline missed"],1)
        self.assertEqual(r["cpu_ms_by_instance"],{"1":100.0})
        self.assertEqual(r["cpu_threads"][0]["one_core_percent"],100.0)
        e={x["name"]:x for x in r["engine_spans"]}
        self.assertEqual(e["Canvas::AcquireGlassBlurTextures"]["count"],1)
        self.assertEqual(e["Canvas::saveLayer"]["duration_ms"]["p50"],3)
        c={x["name"]:x for x in r["engine_counter_samples"]}
        self.assertEqual(c["Cv.SaveLayerCnt"]["raw_values"]["max"],6)
        self.assertEqual(c["Cv.HyperMatCnt"]["raw_values"]["p99"],7)
        self.assertEqual(r["gpu_render_tracks"],[{"track_id":8,"slices":2,"interval_union_ms":30.0}])

    def test_missing_is_not_zero(self):
        self.db.execute("DROP TABLE actual_frame_timeline_slice")
        self.db.execute("DROP TABLE gpu_slice")
        self.db.execute("DROP TABLE sched")
        r=glass_trace.analyze(self.db,"com.miui.home",100,200)
        self.assertIsNone(r["frame_timeline_by_layer"])
        self.assertFalse(r["cpu_ms_by_instance"])
        self.assertFalse(r["gpu_render_tracks"])
        self.assertTrue(any("GPU cost unknown" in s for s in r["warnings"]))

    def test_bad_window_process(self):
        with self.assertRaises(ValueError):
            glass_trace.analyze(self.db,"com.miui.home",1000,2000)
        with self.assertRaises(ValueError):
            glass_trace.analyze(self.db,"missing",100,200)

if __name__=="__main__":
    unittest.main()
