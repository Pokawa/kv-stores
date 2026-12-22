package org.tkobciam.concurrent;

import java.util.Map;
import java.util.concurrent.ConcurrentNavigableMap;

import org.tkobciam.concurrent.jiffy.Batch;

public interface MultiversionNavigableMap<K, V> extends ConcurrentNavigableMap<K, V>, Map<K,V> {
	final static long NEWEST_VERSION = -1;
	
	long getSnapshotVersion();
	
	long getCurrentVersion();
	
	MultiversionNavigableMapSnapshot<K, V> snapshot(long version);

	MultiversionNavigableMapSnapshot<K, V> snapshot();
	
	@Override
	MultiversionNavigableMap<K, V> subMap(K fromKey, boolean fromInclusive, K toKey, boolean toInclusive);

	@Override
	MultiversionNavigableMap<K,V> headMap(K toKey, boolean inclusive);

	@Override
	MultiversionNavigableMap<K,V> tailMap(K fromKey, boolean inclusive);

	@Override
	MultiversionNavigableMap<K,V> subMap(K fromKey, K toKey);

	@Override
	MultiversionNavigableMap<K,V> headMap(K toKey);

	@Override
	MultiversionNavigableMap<K,V> tailMap(K fromKey);
	
	@Override
	MultiversionNavigableMap<K,V> descendingMap();

	void put(Batch<K, V> batch);
}
