package org.tkobciam.concurrent;

public interface MultiversionNavigableMapSnapshot<K, V> extends MultiversionNavigableMap<K, V>, AutoCloseable {	
	@Override
	void close();
	
	void update();
	
	static public class SnapshotClosedException extends RuntimeException {
		private static final long serialVersionUID = -3250162343190016750L;

		public SnapshotClosedException() {
			super("Snapshot already closed.");
		}
	}
}
