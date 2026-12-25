#!/usr/bin/env python3
"""Read-only analysis of an exported Perfetto SQLite trace database."""
import argparse
from collections import Counter, defaultdict
import json
import math
from pathlib import Path
import sqlite3

NS_MS = 1_000_000
TRACE_NAMES = (
    "Canvas::AcquireGlassBlurTextures",
    "Canvas::DrawHyperMaterial",
    "Canvas::DrawHyperMaterial::CacheHit",
    "DrawHyperMaterial::BlurHitBloomMiss",
    "DrawHyperMaterial::BlurMiss",
    "DrawHyperMaterial::BothCacheHit",
    "DrawHyperMaterial::BuildConfig",
    "DrawHyperMaterial::ShouldProcess",
    "DrawHyperMaterial::TwoLayerCache",
    "InlinePassContext::EndPass",
    "Canvas::saveLayer",
    "Canvas::saveLayerWithoutBounds",
    "ApplyBlur::ComposeTextures",
    "MakeBaseBlurImage",
    "MakeReflectBlurImage",
    "GPURasterizer::Draw",
)
COUNTERS = (
    "Cv.SaveLayerCnt", "Cv.SaveLyrDurUs", "Cv.HyperMatCnt",
    "Cv.TotalCnt", "Cv.TotalDurUs",
)


def quantiles(values):
    """Nearest-rank percentiles. A missing trace source stays null."""
    xs = sorted(values)
    if not xs:
        return None
    return {
        "n": len(xs),
        **{f"p{p}": round(xs[max(0, math.ceil(p * len(xs) / 100) - 1)], 3)
           for p in (50, 95, 99)},
        "max": round(xs[-1], 3),
    }


def cols(db, table):
    # All table names are fixed literals in this module.
    return {r[1] for r in db.execute(f"PRAGMA table_info({table})")}


def has(db, table, wanted):
    return set(wanted.split()) <= cols(db, table)


def clip(ts, dur, lo, hi):
    return max(0, min(ts + dur, hi) - max(ts, lo))


def interval_union(intervals):
    total = 0
    end = None
    for left, right in sorted(intervals):
        if end is None or left > end:
            total += right - left
            end = right
        elif right > end:
            total += right - end
            end = right
    return total


def trace_bounds(db):
    if has(db, "trace_bounds", "start_ts end_ts"):
        r = db.execute("SELECT start_ts,end_ts FROM trace_bounds LIMIT 1").fetchone()
        if r and r[0] is not None and r[0] < r[1]:
            return r[0], r[1], "trace_bounds"
    extents = []
    for table in ("actual_frame_timeline_slice", "sched", "slice", "gpu_slice"):
        if has(db, table, "ts dur"):
            lo, hi = db.execute(
                f"SELECT MIN(ts),MAX(ts+dur) FROM {table} WHERE dur>=0"
            ).fetchone()
            if lo is not None:
                extents.append((lo, hi))
    if not extents:
        raise ValueError("No timed source in the exported DB")
    return min(a for a, _ in extents), max(b for _, b in extents), "observed events"


def analyze(db, process_name, start_ms=0, end_ms=None, gpu_tracks=()):
    start, stop, source = trace_bounds(db)
    lo = start + round(start_ms * NS_MS)
    hi = stop if end_ms is None else min(stop, start + round(end_ms * NS_MS))
    if not start <= lo < hi:
        raise ValueError("Requested time window is outside the trace")
    period = (hi-lo) / NS_MS
    info = {
        "window_ms": [round((lo-start)/NS_MS, 3), round((hi-start)/NS_MS, 3)],
        "window_origin": source, "process": process_name,
        "warnings": [],
    }
    if not has(db, "process", "upid pid name"):
        raise ValueError("process table missing in export")
    instances = list(db.execute("SELECT upid,pid FROM process WHERE name=?", (process_name,)))
    if not instances:
        raise ValueError(f"Process {process_name!r} not found")
    info["instances"] = [dict(upid=u, pid=p) for u,p in instances]
    if len(instances) > 1:
        info["warnings"].append("Multiple launcher process instances: do not combine them.")
    app_ids = {u for u,p in instances}

    frame_groups = defaultdict(list)
    fcols = "ts dur upid layer_name surface_frame_token display_frame_token present_type jank_type"
    if has(db, "actual_frame_timeline_slice", fcols):
        rows = db.execute("""
            SELECT f.ts,f.dur,f.upid,f.layer_name,f.surface_frame_token,
                   f.display_frame_token,f.present_type,f.jank_type
            FROM actual_frame_timeline_slice f JOIN process p USING(upid)
            WHERE p.name=? AND f.surface_frame_token IS NOT NULL
              AND f.ts>=? AND f.ts+f.dur<=? AND f.dur>=0
            ORDER BY f.ts
        """, (process_name, lo, hi))
        for ts, dur, upid, layer, token, display, present, jank in rows:
            frame_groups[upid, layer].append((ts, dur, token, display, present, jank))
        # Screen presentation cadence only when there is an actual matched display
        # timeline row; no substitution of app-frame finish time for presentation.
        displays = defaultdict(set)
        for token, ts, dur in db.execute("""
            SELECT display_frame_token,ts,dur FROM actual_frame_timeline_slice
            WHERE surface_frame_token IS NULL AND display_frame_token IS NOT NULL
            AND dur>=0 AND ts+dur>=? AND ts+dur<=?
        """, (lo,hi)):
            displays[token].add(ts+dur)
        timeline = []
        for (upid,layer), events in frame_groups.items():
            # Same token can appear more than once. Keep the observed rows for
            # jank/present labels, only count unique tokens for app latency.
            tokens = defaultdict(list)
            for event in events:
                tokens[event[2]].append(event)
            starts = sorted(min(e[0] for e in es) for es in tokens.values())
            duration = [max(e[1] for e in es)/NS_MS for es in tokens.values()]
            display_tokens = {e[3] for e in events if e[3] is not None
                              and "drop" not in (e[4] or "").lower()}
            presents = sorted({next(iter(displays[t])) for t in display_tokens
                               if len(displays[t]) == 1})
            timeline.append({
                "upid": upid, "layer": layer,
                "frame_rows": len(events), "unique_app_frame_tokens": len(tokens),
                "app_frame_duration_ms": quantiles(duration),
                "app_start_interval_ms": quantiles([(b-a)/NS_MS for a,b in zip(starts, starts[1:])]),
                "matched_display_tokens": len(presents),
                "matched_display_end_interval_ms": quantiles([(b-a)/NS_MS for a,b in zip(presents,presents[1:])]),
                "present_type_rows": dict(Counter(e[4] or "<missing>" for e in events)),
                "jank_type_rows": dict(Counter(e[5] or "<missing>" for e in events)),
            })
        info["frame_timeline_by_layer"] = timeline
        if not timeline:
            info["warnings"].append("No complete launcher surface frames in window; static idle can legitimately have none.")
    else:
        info["frame_timeline_by_layer"] = None
        info["warnings"].append("FrameTimeline source/table not captured; no app frame percentiles.")

    thread_cpu = defaultdict(float)
    if has(db, "sched", "ts dur utid") and has(db, "thread", "utid upid name tid"):
        rows = db.execute("""
            SELECT t.upid,t.tid,t.name,s.ts,s.dur
            FROM sched s JOIN thread t USING(utid) JOIN process p USING(upid)
            WHERE p.name=? AND s.ts<? AND s.ts+s.dur>? AND s.dur>=0
        """, (process_name, hi, lo))
        for u,tid,name,ts,dur in rows:
            thread_cpu[u,tid,name] += clip(ts,dur,lo,hi)/NS_MS
    info["cpu_threads"] = [dict(upid=u,tid=tid,thread=name,cpu_ms=round(ms,3),
                                one_core_percent=round(ms/period*100,2))
                           for (u,tid,name),ms in sorted(thread_cpu.items(),
                                                        key=lambda item:-item[1])]
    info["cpu_ms_by_instance"] = {str(u):round(sum(ms for (pu,_,_),ms in thread_cpu.items()
                                                        if u==pu),3)
                                  for u in app_ids if any(u==pu for pu,_,_ in thread_cpu)}
    if not thread_cpu:
        info["warnings"].append("No sched CPU slices for launcher; cannot infer CPU idle vs missing source.")

    spans = defaultdict(list)
    if has(db, "slice", "ts dur name track_id") and has(db, "thread_track", "id utid") and has(db, "thread", "utid upid"):
        rows = db.execute("""
            SELECT t.upid,s.name,s.dur FROM slice s JOIN thread_track tr ON tr.id=s.track_id
            JOIN thread t USING(utid) JOIN process p USING(upid)
            WHERE p.name=? AND s.ts>=? AND s.ts+s.dur<=? AND s.dur>=0
        """, (process_name,lo,hi))
        for u,name,dur in rows:
            # Exact spelling is preferred; tolerate verified variable suffixes.
            key = name if name in TRACE_NAMES else None
            if key is None and name:
                for prefix in ("GPURasterizer::Draw", "Canvas::saveLayer", "MakeBaseBlurImage", "MakeReflectBlurImage"):
                    if name.startswith(prefix + " ") or name.startswith(prefix + ":"):
                        key = prefix
                        break
            if key:
                spans[u,key].append(dur/NS_MS)
    info["engine_spans"] = [dict(upid=u,name=name,count=len(durs),
                                  inclusive_ms=round(sum(durs),3),
                                  duration_ms=quantiles(durs))
                            for (u,name),durs in sorted(spans.items())]
    info["engine_spans_warning"] = "Only emitted launcher thread-track slices; absence is unknown, not zero. Inclusive durations can overlap. EndPass/Acquire/Compose counts do not prove full-screen area."
    if not spans:
        info["warnings"].append("No verified engine markers captured; cache/blur/SaveLayer counts unknown.")

    raw_counters = defaultdict(list)
    # Prefer proven process/thread ownership; cannot attribute same-named global counters.
    if has(db,"counter","track_id ts value") and has(db,"counter_track","id name"):
        for table, joins in [
            ("process_counter_track","JOIN process p ON tr.upid=p.upid"),
            ("thread_counter_track","JOIN thread t USING(utid) JOIN process p USING(upid)"),
        ]:
            if not has(db, table, "id " + ("upid" if table.startswith("process") else "utid")):
                continue
            placeholders = ",".join("?" for _ in COUNTERS)
            query = f"""
                SELECT p.upid,ctr.id,ctr.name,c.value FROM counter c
                JOIN counter_track ctr ON ctr.id=c.track_id JOIN {table} tr ON ctr.id=tr.id
                {joins}
                WHERE p.name=? AND c.ts>=? AND c.ts<? AND ctr.name IN ({placeholders})
            """
            for u,tr,name,v in db.execute(query,(process_name,lo,hi,*COUNTERS)):
                if v is not None and math.isfinite(v):
                    raw_counters[u,tr,name].append(v)
    info["engine_counter_samples"] = [dict(upid=u,track_id=tr,name=name,raw_values=quantiles(v))
                                      for (u,tr,name),v in sorted(raw_counters.items())]
    info["engine_counter_warning"] = "Raw counter sample distributions only; counter cadence/reset semantics must be verified before summing."

    observed_gpu = defaultdict(list)
    if has(db, "gpu_slice", "track_id ts dur name"):
        for tr,ts,dur,name in db.execute("""
            SELECT track_id,ts,dur,name FROM gpu_slice WHERE ts<? AND ts+dur>? AND dur>0
        """,(hi,lo)):
            if not gpu_tracks or tr in gpu_tracks:
                observed_gpu[tr].append((max(ts,lo),min(ts+dur,hi)))
    info["gpu_render_tracks"] = [dict(track_id=tr,slices=len(intervals),
        interval_union_ms=round(interval_union(intervals)/NS_MS,3))
        for tr,intervals in sorted(observed_gpu.items())]
    info["gpu_warning"] = "GPU render-stage union per track; not GPU busy time or launcher attribution. --gpu-track restricts to IDs independently identified in Perfetto UI."
    if not observed_gpu:
        info["warnings"].append("No gpu_slice render stages; GPU cost unknown (do not infer from app duration).")
    return info


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("db", type=Path, help="Trace Processor exported SQLite database")
    ap.add_argument("--process",default="com.miui.home")
    ap.add_argument("--start-ms",type=float,default=0)
    ap.add_argument("--end-ms",type=float)
    ap.add_argument("--gpu-track",type=int,action="append",default=[])
    args=ap.parse_args()
    if any(not math.isfinite(v) or v<0 for v in (args.start_ms,args.end_ms) if v is not None):
        ap.error("window must be nonnegative and finite")
    with sqlite3.connect(args.db.resolve().as_uri()+"?mode=ro",uri=True) as db:
        db.execute("PRAGMA query_only=ON")
        try:
            print(json.dumps(analyze(db,args.process,args.start_ms,args.end_ms,args.gpu_track),
                             ensure_ascii=False,indent=2))
        except ValueError as e:
            ap.error(str(e))

if __name__=="__main__":
    main()
