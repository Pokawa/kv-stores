package org.tkobciam.concurrent.conctest;

import java.util.*;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.tkobciam.concurrent.MultiversionNavigableMap;
import org.tkobciam.concurrent.conctest.ConcurrentMapTest.ScenarioConfiguration;
import org.tkobciam.concurrent.conctest.Trace.BatchEvent;
import org.tkobciam.concurrent.conctest.Trace.DeleteEvent;
import org.tkobciam.concurrent.conctest.Trace.Event;
import org.tkobciam.concurrent.conctest.Trace.GetEvent;
import org.tkobciam.concurrent.conctest.Trace.PutEvent;
import org.tkobciam.concurrent.conctest.Trace.SnapshotEvent;
import org.tkobciam.concurrent.conctest.Trace.TimestampEvent;
import org.tkobciam.concurrent.jiffy.Batch;
import org.tkobciam.concurrent.jiffy.Jiffy;
import org.tkobciam.concurrent.jiffy.RuntimeStatistics;

public class WorkerThread extends Thread {

    private static final Logger logger = LoggerFactory.getLogger(WorkerThread.class);

    int threadId;
    int threads;

    boolean dedicatedSnapshotsRun = false;
    boolean runOnlySnapshots = false;

    // MultiversionNavigableMap<Integer, String> map;
    AbstractMap<Integer, String> map;
    ScenarioConfiguration conf;
    Random random;

    Trace trace;
    int seqNum;

    boolean performanceRun;
    int performanceRunHash = 0;

    WorkerStatistics statistics;

    private volatile boolean quit = false;

    public WorkerThread(int threadId, int threads, AbstractMap<Integer, String> map,
                        ScenarioConfiguration conf, Random random, boolean performanceRun) {

        this.threadId = threadId;
        this.threads = threads;

        this.map = map;
        this.conf = conf;
        this.random = random;

        this.trace = performanceRun ? null : new Trace(threadId);
        this.performanceRun = performanceRun;
        this.seqNum = 0;

        this.statistics = new WorkerStatistics(threadId);
    }

    @Override
    public void run() {
        System.out.format("Thread %d starting\n", threadId);
        int tsCounter = 0;
        statistics.elapsedMilliseconds = System.currentTimeMillis();
        while (!quit) {
            if (tsCounter % conf.operationsPerTimestamp == 0) {
                long timestamp = System.nanoTime();
                if (trace != null)
                    trace.append(new TimestampEvent(timestamp));
            }

            Event e = null;

            float n = random.nextFloat();

            if (n <= conf.getFrac)
                e = doGet();
            else if (n <= conf.getFrac + conf.putDelFrac)
                e = doPutDel();

            trace.append(e);
            tsCounter++;
        }

        statistics.elapsedMilliseconds = System.currentTimeMillis() - statistics.elapsedMilliseconds
                + (performanceRunHash % 2);

        System.out.format("Thread %d joining\n", threadId);
    }

    private Event doGet() {
        int key = random.nextInt(conf.keys);
        String value = map.get(key);
        logger.info(String.format("get %s %s", key, value));

        statistics.gets++;

        GetEvent e = performanceRun ? null : new GetEvent(key, value);
        performanceRunHash ^= value == null ? 42 : value.hashCode();
        return e;
    }

    private Event doPutDel() {
        int key = random.nextInt(conf.keys);
        boolean performPut = random.nextFloat() <= 0.5f;

        Event e;
        if (performPut) {
            String value = String.format(String.format("%d_%d", threadId, seqNum));
            seqNum++;
            String oldValue = map.put(key, value);
            logger.info(String.format("get %s %s (%s)", key, value, oldValue));

            statistics.puts++;

            e = performanceRun ? null : new PutEvent(key, value, oldValue);
            performanceRunHash ^= value == null ? 42 : value.hashCode();
        } else {
            String oldValue = map.remove(key);
            logger.info(String.format("del %s (%s)", key, oldValue));

            statistics.deletes++;

            e = performanceRun ? null : new DeleteEvent(key, oldValue);
            performanceRunHash ^= oldValue == null ? 42 : oldValue.hashCode();
        }
        return e;
    }

    public void quit() {
        this.quit = true;
    }
}
