package org.tkobciam.concurrent.conctest;

import java.util.HashMap;
import java.util.Map;

import org.tkobciam.utils.Pair;

public class LastSeenValueMapper {

	Map<Integer, Map<Integer, Pair<Integer, String>>> map = new HashMap<>(); // key -> writerThread -> <int_value,
																				// value>
	int traceThreadId;
	
	public LastSeenValueMapper(int traceThreadId) {
		this.traceThreadId = traceThreadId;
	}

	public boolean evaluateSeenValue(int key, String s) {
		if (s == null)
			return true;

		String[] parts = s.split("_");
		int writeThreadId = Integer.parseInt(parts[0]);
		int writeSeqNum = Integer.parseInt(parts[1]);

		Map<Integer, Pair<Integer, String>> threadValueMap = map.get(key);
		if (threadValueMap == null) {
			threadValueMap = new HashMap<>();
			map.put(key, threadValueMap);
		}

		boolean ret = true;

		Pair<Integer, String> lastValue = threadValueMap.get(writeThreadId);
		if (lastValue != null && lastValue.first > writeSeqNum) { 
			ret = false;
			System.out.format("Thread %d first saw %s, then %s\n", traceThreadId, lastValue.second, s);
		}
			
		threadValueMap.put(writeThreadId, Pair.makePair(writeSeqNum, s));

		return ret;
	}
}
