package org.tkobciam.concurrent.conctest;

import org.tkobciam.concurrent.conctest.Trace.Event;
import org.tkobciam.concurrent.conctest.Trace.TimestampEvent;
import org.tkobciam.utils.Pair;

public class Node {
	public static Event ROOT_EVENT = new TimestampEvent(0);

	Event event;
	long minTimestamp = 0;
	long maxTimestamp = Long.MAX_VALUE;

	public Node(Event event) {
		this.event = event;
	}

	// -1 for anything that is not a proper event
	public int getThreadId() {
		if (event == null)
			return -1;
		return event.threadId;
	}

	public int getSeqNum() {
		if (event == null)
			return -1;
		return event.seq;
	}

	public boolean isUpdating() {
		if (event == null)
			return false;
		return event.isUpdating();
	}

	public int[] getUpdatedKeys() {
		if (event == null)
			return null;
		return event.getUpdatedKeys();
	}

	public Pair<Integer, String>[] getWrittenValues() {
		if (event == null)
			return null;
		return event.getWrittenValues();
	}

	public Pair<Integer, String>[] getWitnessValue() {
		if (event == null)
			return null;

		return event.getWitnessValues();
	}

	@Override
	public String toString() {
		String desc = event == null ? "null" : event.toString();
		return String.format("%s [%d/%d]", desc, minTimestamp, maxTimestamp);
	}

	@Override
	public boolean equals(Object o) {
		if (!(o instanceof Node)) {
			return false;
		}
		Node t = (Node) o;

		if (event == null && t.event == null)
			return true;
		if (event != null && t.event == null)
			return false;
		if (event == null && t.event != null)
			return false;
		return event.equals(t.event);
	}
}