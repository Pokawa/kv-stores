package org.tkobciam.concurrent.jiffy;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.BitSet;
import java.util.Collection;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import java.util.Map.Entry;
import java.util.NavigableMap;
import java.util.NavigableSet;
import java.util.NoSuchElementException;
import java.util.Random;
import java.util.Set;
import java.util.TreeMap;

import org.tkobciam.concurrent.MultiversionNavigableMap;
import org.tkobciam.concurrent.MultiversionNavigableMapSnapshot;
import org.tkobciam.concurrent.jiffy.Batch;
import org.tkobciam.concurrent.jiffy.Jiffy;

import junit.framework.Test;

public class JiffyTest extends JSR166TestCase {
	public static void main(String[] args) {
		main(suite(), args);
	}

	public static Test suite() {
		class Implementation implements MapImplementation {
			public Class<?> klazz() {
				return Jiffy.class;
			}

			public Map emptyMap() {
				return new Jiffy<>();
			}

			public Object makeKey(int i) {
				return i;
			}

			public Object makeValue(int i) {
				return i;
			}

			public boolean isConcurrent() {
				return true;
			}

			public boolean permitsNullKeys() {
				return false;
			}

			public boolean permitsNullValues() {
				return false;
			}

			public boolean supportsSetValue() {
				return false;
			}
		}

		return newTestSuite(JiffyTest.class, MapTest.testSuite(new Implementation()));
	}

	protected static MultiversionNavigableMap mapEmpty() {
		return new Jiffy<>();
	}

	/**
	 * Returns a new map from Integers 1-5 to Strings "A"-"E".
	 */
	private static MultiversionNavigableMap map5() {
		MultiversionNavigableMap map = mapEmpty();
		
		assertTrue(map.isEmpty());
		map.put(one, "A");
		map.put(five, "E");
		map.put(three, "C");
		map.put(two, "B");
		map.put(four, "D");
		assertFalse(map.isEmpty());
		assertEquals(5, map.size());
		return map;
	}

	private static long getCurrentTime(MultiversionNavigableMap map) {
		return ((Jiffy) map).getCurrentVersion();
	}

	private static Pair<MultiversionNavigableMap, Map<Integer, Long>> map5Versions() {
		MultiversionNavigableMap<Integer, String> map = mapEmpty();
		Map<Integer, Long> versionTimeMap = new HashMap<>();
		assertTrue(map.isEmpty());
		Map<Integer, List<MultiversionNavigableMap<Integer, String>>> snapshotMap = new HashMap<>();
		int versionCounter = 0;
		Map<Integer, NavigableMap<Integer, String>> keyValuePairs = versionToKeysMap();

		Batch<Integer, String> batch = new Batch<>();
		batch.put(two, "B");
		batch.put(ten, "J");
		map.put(batch); // v1
		versionCounter++;
		versionTimeMap.put(versionCounter, getCurrentTime(map));

		MultiversionNavigableMap<Integer, String> permanentSnapshot = map.snapshot(); // don't close it

		snapshotBuildCheck(map, versionTimeMap, versionCounter, keyValuePairs);

		batch = new Batch<>();
		batch.put(five, "E");
		batch.remove(ten);
		map.put(batch); // v2
		versionCounter++;
		versionTimeMap.put(versionCounter, getCurrentTime(map));

		snapshotBuildCheck(map, versionTimeMap, versionCounter, keyValuePairs);

		batch = new Batch<>();
		batch.put(four, "D");
		batch.put(six, "F");
		map.put(batch); // v3
		versionCounter++;
		versionTimeMap.put(versionCounter, getCurrentTime(map));

		snapshotBuildCheck(map, versionTimeMap, versionCounter, keyValuePairs);

		map.remove(three); // should do nothing

		snapshotBuildCheck(map, versionTimeMap, versionCounter, keyValuePairs);

		batch = new Batch<>();
		batch.put(five, "EE");
		batch.put(seven, "GG");
		map.put(batch); // v4
		versionCounter++;
		versionTimeMap.put(versionCounter, getCurrentTime(map));

		snapshotBuildCheck(map, versionTimeMap, versionCounter, keyValuePairs);

		map.put(eight, "H"); // v5
		versionCounter++;
		versionTimeMap.put(versionCounter, getCurrentTime(map));

		snapshotBuildCheck(map, versionTimeMap, versionCounter, keyValuePairs);

		map.put(one, "A"); // v6
		versionCounter++;
		versionTimeMap.put(versionCounter, getCurrentTime(map));

		snapshotBuildCheck(map, versionTimeMap, versionCounter, keyValuePairs);

		batch = new Batch<>();
		batch.put(seven, "GGG");
		batch.remove(nine);
		map.put(batch); // v7
		versionCounter++;
		versionTimeMap.put(versionCounter, getCurrentTime(map));

		snapshotBuildCheck(map, versionTimeMap, versionCounter, keyValuePairs);

		map.remove(five); // v8
		versionCounter++;
		versionTimeMap.put(versionCounter, getCurrentTime(map));

		snapshotBuildCheck(map, versionTimeMap, versionCounter, keyValuePairs);

		map.put(eleven, "K"); // v9
		versionCounter++;
		versionTimeMap.put(versionCounter, getCurrentTime(map));

		snapshotBuildCheck(map, versionTimeMap, versionCounter, keyValuePairs);

		assertFalse(map.isEmpty());
		assertEquals(7, map.size());

		// System.out.println("Permanent snapshot antiremoval operation: " +
		// permanentSnapshot.size());

		return new Pair<>(map, versionTimeMap);
	}

	private static void snapshotBuildCheck(MultiversionNavigableMap<Integer, String> map,
			Map<Integer, Long> versionTimeMap, int versionCounter,
			Map<Integer, NavigableMap<Integer, String>> keyValuePairs) {
		// snapshotBuildCheck(map, versionCounter, keyValuePairs, false);
		snapshotBuildCheck(map, versionTimeMap, versionCounter, keyValuePairs, true);
	}

	private static void snapshotBuildCheck(MultiversionNavigableMap<Integer, String> map,
			Map<Integer, Long> versionTimeMap, int versionCounter,
			Map<Integer, NavigableMap<Integer, String>> keyValuePairs, boolean DEBUG) {
		MultiversionNavigableMapSnapshot<Integer, String> snapshot = map.snapshot();
		assertTrue(equalContains(keyValuePairs.get(versionCounter), snapshot));
		snapshot.close();
		for (int i = 1; i <= versionCounter; i++) {
			long time = versionTimeMap.get(i);

			MultiversionNavigableMapSnapshot<Integer, String> versionSnapshot = map.snapshot(time);

			if (DEBUG) {
				System.out.format("version: %d/%d\n", i, time);
				System.out.println("- expected: " + keyValuePairs.get(i));
				System.out.println("- actual: " + versionSnapshot.toString());
				if (i == versionCounter) {
					System.out.println("- current version: " + map.getCurrentVersion());
				}
			}

			assertTrue(equalContains(keyValuePairs.get(i), versionSnapshot));
			versionSnapshot.close();
		}

		if (DEBUG)
			System.out.println();
	}

	private static boolean equalContains(NavigableMap<Integer, String> a, NavigableMap<Integer, String> b) {
		boolean ret = true;
		for (var e : a.entrySet()) {
			var key = e.getKey();
			if (!e.getValue().equals(b.get(key))) {
				ret = false;
				break;
			}
		}
		for (var e : b.entrySet()) {
			var key = e.getKey();
			if (!e.getValue().equals(a.get(key))) {
				ret = false;
				break;
			}
		}

		return ret;
	}

	private static class Pair<F, S> {
		public F first;
		public S second;

		public Pair(F first, S second) {
			this.first = first;
			this.second = second;
		}
	}

	private static Map<Integer, NavigableMap<Integer, String>> versionToKeysMap() {
		Map<Integer, NavigableMap<Integer, String>> map = new HashMap<>();

		NavigableMap<Integer, String> tmp = new TreeMap<>();
		tmp.put(two, "B");
		tmp.put(ten, "J");
		map.put(1, tmp);

		tmp = new TreeMap<>();
		tmp.put(two, "B");
		tmp.put(five, "E");
		map.put(2, tmp);

		tmp = new TreeMap<>();
		tmp.put(two, "B");
		tmp.put(four, "D");
		tmp.put(five, "E");
		tmp.put(six, "F");
		map.put(3, tmp);

		tmp = new TreeMap<>();
		tmp.put(two, "B");
		tmp.put(four, "D");
		tmp.put(five, "EE");
		tmp.put(six, "F");
		tmp.put(seven, "GG");
		map.put(4, tmp);

		tmp = new TreeMap<>();
		tmp.put(two, "B");
		tmp.put(four, "D");
		tmp.put(five, "EE");
		tmp.put(six, "F");
		tmp.put(seven, "GG");
		tmp.put(eight, "H");
		map.put(5, tmp);

		tmp = new TreeMap<>();
		tmp.put(one, "A");
		tmp.put(two, "B");
		tmp.put(four, "D");
		tmp.put(five, "EE");
		tmp.put(six, "F");
		tmp.put(seven, "GG");
		tmp.put(eight, "H");
		map.put(6, tmp);

		tmp = new TreeMap<>();
		tmp.put(one, "A");
		tmp.put(two, "B");
		tmp.put(four, "D");
		tmp.put(five, "EE");
		tmp.put(six, "F");
		tmp.put(seven, "GGG");
		tmp.put(eight, "H");
		map.put(7, tmp);

		tmp = new TreeMap<>();
		tmp.put(one, "A");
		tmp.put(two, "B");
		tmp.put(four, "D");
		tmp.put(six, "F");
		tmp.put(seven, "GGG");
		tmp.put(eight, "H");
		map.put(8, tmp);

		tmp = new TreeMap<>();
		tmp.put(one, "A");
		tmp.put(two, "B");
		tmp.put(four, "D");
		tmp.put(six, "F");
		tmp.put(seven, "GGG");
		tmp.put(eight, "H");
		tmp.put(eleven, "K");
		map.put(9, tmp);

		return map;
	}

//	public void testMap5Versions() {
//		var pair = map5Versions();
//	}

//  FIX
//	public void testSnapshotClosedException() {
//		var pair = map5Versions();
//		MultiversionNavigableMap<Integer, String> map = pair.first;
//		MultiversionNavigableMapSnapshot<Integer, String> snapshot = map.snapshot();
//		MultiversionNavigableMap<Integer, String> submap = snapshot.subMap(4, 7);
//		assertEquals(submap.get(4), "D");
//		snapshot.close();
//		try {
//			snapshot.get(4);
//			shouldThrow();
//		} catch (SnapshotClosedException success) {
//		}
//		try {
//			submap.get(4);
//			shouldThrow();
//		} catch (SnapshotClosedException success) {
//		}
//	}

//    /**
//     * clear removes all pairs
//     */
//    public void testClear() {
//        MultiversionNavigableMap map = map5();
//        map.clear();
//        assertEquals(0, map.size());
//    }

//    /**
//     * copy constructor creates map equal to source map
//     */
//    public void testConstructFromSorted() {
//        MultiversionNavigableMap map = map5();
//        MultiversionNavigableMap map2 = new MultiversionNavigableMap(map);
//        assertEquals(map, map2);
//    }

//    /**
//     * Maps with same contents are equal
//     */
//    public void testEquals() {
//        MultiversionNavigableMap map1 = map5();
//        MultiversionNavigableMap map2 = map5();
//        assertEquals(map1, map2);
//        assertEquals(map2, map1);
//        map1.clear();
//        assertFalse(map1.equals(map2));
//        assertFalse(map2.equals(map1));
//    }

	/**
	 * containsKey returns true for contained key
	 */
	public void testContainsKey() {
		MultiversionNavigableMap map = map5();
		assertTrue(map.containsKey(one));
		assertFalse(map.containsKey(zero));
	}

	/**
	 * containsValue returns true for held values
	 */
//	public void testContainsValue() {
//		MultiversionNavigableMap map = map5();
//		assertTrue(map.containsValue("A"));
//		assertFalse(map.containsValue("Z"));
//	}

	/**
	 * get returns the correct element at the given key, or null if not present
	 */
	public void testGet() {
		MultiversionNavigableMap map = map5();
		assertEquals("A", (String) map.get(one));
		MultiversionNavigableMap empty = mapEmpty();
		assertNull(empty.get(one));
	}

	/**
	 * isEmpty is true of empty map and false for non-empty
	 */
	public void testIsEmpty() {
		MultiversionNavigableMap empty = mapEmpty();
		MultiversionNavigableMap map = map5();
		assertTrue(empty.isEmpty());
		assertFalse(map.isEmpty());
	}

	/**
	 * firstKey returns first key
	 */
	public void testFirstKey() {
		MultiversionNavigableMap map = map5();
		assertEquals(one, map.firstKey());
	}

	/**
	 * lastKey returns last key
	 */
	public void testLastKey() {
		MultiversionNavigableMap map = map5();
		assertEquals(five, map.lastKey());
	}

	/**
	 * keySet.toArray returns contains all keys
	 */
	public void testKeySetToArray() {
		MultiversionNavigableMap map = map5();
		Set s = map.keySet();
		Object[] ar = s.toArray();
		assertTrue(s.containsAll(Arrays.asList(ar)));
		assertEquals(5, ar.length);
		ar[0] = m10;
		assertFalse(s.containsAll(Arrays.asList(ar)));
	}

	/**
	 * descendingkeySet.toArray returns contains all keys
	 */
	public void testDescendingKeySetToArray() {
		MultiversionNavigableMap map = map5();
		Set s = map.descendingKeySet();
		Object[] ar = s.toArray();
		assertEquals(5, ar.length);
		assertTrue(s.containsAll(Arrays.asList(ar)));
		ar[0] = m10;
		assertFalse(s.containsAll(Arrays.asList(ar)));
	}

	/**
	 * keySet returns a Set containing all the keys
	 */
	public void testKeySet() {
		MultiversionNavigableMap map = map5();
		Set s = map.keySet();
		assertEquals(5, s.size());
		assertTrue(s.contains(one));
		assertTrue(s.contains(two));
		assertTrue(s.contains(three));
		assertTrue(s.contains(four));
		assertTrue(s.contains(five));
	}

	/**
	 * keySet is ordered
	 */
	public void testKeySetOrder() {
		MultiversionNavigableMap map = map5();
		Set s = map.keySet();
		Iterator i = s.iterator();
		Integer last = (Integer) i.next();
		assertEquals(last, one);
		int count = 1;
		while (i.hasNext()) {
			Integer k = (Integer) i.next();
			assertTrue(last.compareTo(k) < 0);
			last = k;
			++count;
		}
		assertEquals(5, count);
	}

	/**
	 * descending iterator of key set is inverse ordered
	 */
	public void testKeySetDescendingIteratorOrder() {
		MultiversionNavigableMap map = map5();
		NavigableSet s = map.navigableKeySet();
		Iterator i = s.descendingIterator();
		Integer last = (Integer) i.next();
		assertEquals(last, five);
		int count = 1;
		while (i.hasNext()) {
			Integer k = (Integer) i.next();
			assertTrue(last.compareTo(k) > 0);
			last = k;
			++count;
		}
		assertEquals(5, count);
	}

	/**
	 * descendingKeySet is ordered
	 */
	public void testDescendingKeySetOrder() {
		MultiversionNavigableMap map = map5();
		Set s = map.descendingKeySet();
		Iterator i = s.iterator();
		Integer last = (Integer) i.next();
		assertEquals(last, five);
		int count = 1;
		while (i.hasNext()) {
			Integer k = (Integer) i.next();
			assertTrue(last.compareTo(k) > 0);
			last = k;
			++count;
		}
		assertEquals(5, count);
	}

	/**
	 * descending iterator of descendingKeySet is ordered
	 */
	public void testDescendingKeySetDescendingIteratorOrder() {
		MultiversionNavigableMap map = map5();
		NavigableSet s = map.descendingKeySet();
		Iterator i = s.descendingIterator();
		Integer last = (Integer) i.next();
		assertEquals(last, one);
		int count = 1;
		while (i.hasNext()) {
			Integer k = (Integer) i.next();
			assertTrue(last.compareTo(k) < 0);
			last = k;
			++count;
		}
		assertEquals(5, count);
	}

	/**
	 * Values.toArray contains all values
	 */
	public void testValuesToArray() {
		MultiversionNavigableMap map = map5();
		Collection v = map.values();
		Object[] ar = v.toArray();
		ArrayList s = new ArrayList(Arrays.asList(ar));
		assertEquals(5, ar.length);
		assertTrue(s.contains("A"));
		assertTrue(s.contains("B"));
		assertTrue(s.contains("C"));
		assertTrue(s.contains("D"));
		assertTrue(s.contains("E"));
	}

	/**
	 * values collection contains all values
	 */
//	public void testValues() {
//		MultiversionNavigableMap map = map5();
//		Collection s = map.values();
//		assertEquals(5, s.size());
//		assertTrue(s.contains("A"));
//		assertTrue(s.contains("B"));
//		assertTrue(s.contains("C"));
//		assertTrue(s.contains("D"));
//		assertTrue(s.contains("E"));
//	}

	/**
	 * entrySet contains all pairs
	 */
	public void testEntrySet() {
		MultiversionNavigableMap map = map5();
		Set s = map.entrySet();
		assertEquals(5, s.size());
		Iterator it = s.iterator();
		while (it.hasNext()) {
			Map.Entry e = (Map.Entry) it.next();
			assertTrue((e.getKey().equals(one) && e.getValue().equals("A"))
					|| (e.getKey().equals(two) && e.getValue().equals("B"))
					|| (e.getKey().equals(three) && e.getValue().equals("C"))
					|| (e.getKey().equals(four) && e.getValue().equals("D"))
					|| (e.getKey().equals(five) && e.getValue().equals("E")));
		}
	}

	/**
	 * descendingEntrySet contains all pairs
	 */
	public void testDescendingEntrySet() {
		MultiversionNavigableMap map = map5();
		Set s = map.descendingMap().entrySet();
		assertEquals(5, s.size());
		Iterator it = s.iterator();
		while (it.hasNext()) {
			Map.Entry e = (Map.Entry) it.next();
			assertTrue((e.getKey().equals(one) && e.getValue().equals("A"))
					|| (e.getKey().equals(two) && e.getValue().equals("B"))
					|| (e.getKey().equals(three) && e.getValue().equals("C"))
					|| (e.getKey().equals(four) && e.getValue().equals("D"))
					|| (e.getKey().equals(five) && e.getValue().equals("E")));
		}
	}

	/**
	 * entrySet.toArray contains all entries
	 */
//	public void testEntrySetToArray() {
//		MultiversionNavigableMap map = map5();
//		Set s = map.entrySet();
//		Object[] ar = s.toArray();
//		assertEquals(5, ar.length);
//		for (int i = 0; i < 5; ++i) {
//			assertTrue(map.containsKey(((Map.Entry) (ar[i])).getKey()));
//			assertTrue(map.containsValue(((Map.Entry) (ar[i])).getValue()));
//		}
//	}

	/**
	 * descendingEntrySet.toArray contains all entries
	 */
//	public void testDescendingEntrySetToArray() {
//		MultiversionNavigableMap map = map5();
//		Set s = map.descendingMap().entrySet();
//		Object[] ar = s.toArray();
//		assertEquals(5, ar.length);
//		for (int i = 0; i < 5; ++i) {
//			assertTrue(map.containsKey(((Map.Entry) (ar[i])).getKey()));
//			assertTrue(map.containsValue(((Map.Entry) (ar[i])).getValue()));
//		}
//	}

	/**
	 * putAll adds all key-value pairs from the given map
	 */
	public void testPutAll() {
		MultiversionNavigableMap empty = mapEmpty();
		MultiversionNavigableMap map = map5();
		// empty.putAll(map);
		Batch batch = new Batch(map);
		empty.put(batch);
		assertEquals(5, empty.size());
		assertTrue(empty.containsKey(one));
		assertTrue(empty.containsKey(two));
		assertTrue(empty.containsKey(three));
		assertTrue(empty.containsKey(four));
		assertTrue(empty.containsKey(five));

		batch = new Batch<>();
		batch.remove(three);
		batch.put(six, "F");
		empty.put(batch);
		assertFalse(empty.containsKey(three));
		assertTrue(empty.containsKey(six));
	}

//    /**
//     * putIfAbsent works when the given key is not present
//     */
//    public void testPutIfAbsent() {
//        MultiversionNavigableMap map = map5();
//        map.putIfAbsent(six, "Z");
//        assertTrue(map.containsKey(six));
//    }

	/**
	 * putIfAbsent does not add the pair if the key is already present
	 */
//    public void testPutIfAbsent2() {
//        MultiversionNavigableMap map = map5();
//        assertEquals("A", map.putIfAbsent(one, "Z"));
//    }

	/**
	 * replace fails when the given key is not present
	 */
//    public void testReplace() {
//        MultiversionNavigableMap map = map5();
//        assertNull(map.replace(six, "Z"));
//        assertFalse(map.containsKey(six));
//    }

//    /**
//     * replace succeeds if the key is already present
//     */
//    public void testReplace2() {
//        MultiversionNavigableMap map = map5();
//        assertNotNull(map.replace(one, "Z"));
//        assertEquals("Z", map.get(one));
//    }

	/**
	 * replace value fails when the given key not mapped to expected value
	 */
//    public void testReplaceValue() {
//        MultiversionNavigableMap map = map5();
//        assertEquals("A", map.get(one));
//        assertFalse(map.replace(one, "Z", "Z"));
//        assertEquals("A", map.get(one));
//    }

	/**
	 * replace value succeeds when the given key mapped to expected value
	 */
//    public void testReplaceValue2() {
//        MultiversionNavigableMap map = map5();
//        assertEquals("A", map.get(one));
//        assertTrue(map.replace(one, "A", "Z"));
//        assertEquals("Z", map.get(one));
//    }

	/**
	 * remove removes the correct key-value pair from the map
	 */
	public void testRemove() {
		MultiversionNavigableMap map = map5();
		map.remove(five);
		assertEquals(4, map.size());
		assertFalse(map.containsKey(five));
	}

//    /**
//     * remove(key,value) removes only if pair present
//     */
//    public void testRemove2() {
//        MultiversionNavigableMap map = map5();
//        assertTrue(map.containsKey(five));
//        assertEquals("E", map.get(five));
//        map.remove(five, "E");
//        assertEquals(4, map.size());
//        assertFalse(map.containsKey(five));
//        map.remove(four, "A");
//        assertEquals(4, map.size());
//        assertTrue(map.containsKey(four));
//    }

	/**
	 * lowerEntry returns preceding entry.
	 */
	public void testLowerEntry() {
		MultiversionNavigableMap map = map5();
		Map.Entry e1 = map.lowerEntry(three);
		assertEquals(two, e1.getKey());

		Map.Entry e2 = map.lowerEntry(six);
		assertEquals(five, e2.getKey());

		Map.Entry e3 = map.lowerEntry(one);
		assertNull(e3);

		Map.Entry e4 = map.lowerEntry(zero);
		assertNull(e4);
	}

	/**
	 * higherEntry returns next entry.
	 */
	public void testHigherEntry() {
		MultiversionNavigableMap map = map5();
		Map.Entry e1 = map.higherEntry(three);
		assertEquals(four, e1.getKey());

		Map.Entry e2 = map.higherEntry(zero);
		assertEquals(one, e2.getKey());

		Map.Entry e3 = map.higherEntry(five);
		assertNull(e3);

		Map.Entry e4 = map.higherEntry(six);
		assertNull(e4);
	}

	/**
	 * floorEntry returns preceding entry.
	 */
	public void testFloorEntry() {
		MultiversionNavigableMap map = map5();
		Map.Entry e1 = map.floorEntry(three);
		assertEquals(three, e1.getKey());

		Map.Entry e2 = map.floorEntry(six);
		assertEquals(five, e2.getKey());

		Map.Entry e3 = map.floorEntry(one);
		assertEquals(one, e3.getKey());

		Map.Entry e4 = map.floorEntry(zero);
		assertNull(e4);
	}

	/**
	 * ceilingEntry returns next entry.
	 */
	public void testCeilingEntry() {
		MultiversionNavigableMap map = map5();
		Map.Entry e1 = map.ceilingEntry(three);
		assertEquals(three, e1.getKey());

		Map.Entry e2 = map.ceilingEntry(zero);
		assertEquals(one, e2.getKey());

		Map.Entry e3 = map.ceilingEntry(five);
		assertEquals(five, e3.getKey());

		Map.Entry e4 = map.ceilingEntry(six);
		assertNull(e4);
	}

	/**
	 * lowerEntry, higherEntry, ceilingEntry, and floorEntry return immutable
	 * entries
	 */
	public void testEntryImmutability() {
		MultiversionNavigableMap map = map5();
		Map.Entry e = map.lowerEntry(three);
		assertEquals(two, e.getKey());
		try {
			e.setValue("X");
			shouldThrow();
		} catch (UnsupportedOperationException success) {
		}
		e = map.higherEntry(zero);
		assertEquals(one, e.getKey());
		try {
			e.setValue("X");
			shouldThrow();
		} catch (UnsupportedOperationException success) {
		}
		e = map.floorEntry(one);
		assertEquals(one, e.getKey());
		try {
			e.setValue("X");
			shouldThrow();
		} catch (UnsupportedOperationException success) {
		}
		e = map.ceilingEntry(five);
		assertEquals(five, e.getKey());
		try {
			e.setValue("X");
			shouldThrow();
		} catch (UnsupportedOperationException success) {
		}
	}

	/**
	 * lowerKey returns preceding element
	 */
	public void testLowerKey() {
		MultiversionNavigableMap q = map5();
		Object e1 = q.lowerKey(three);
		assertEquals(two, e1);

		Object e2 = q.lowerKey(six);
		assertEquals(five, e2);

		Object e3 = q.lowerKey(one);
		assertNull(e3);

		Object e4 = q.lowerKey(zero);
		assertNull(e4);
	}

	/**
	 * higherKey returns next element
	 */
	public void testHigherKey() {
		MultiversionNavigableMap q = map5();
		Object e1 = q.higherKey(three);
		assertEquals(four, e1);

		Object e2 = q.higherKey(zero);
		assertEquals(one, e2);

		Object e3 = q.higherKey(five);
		assertNull(e3);

		Object e4 = q.higherKey(six);
		assertNull(e4);
	}

	/**
	 * floorKey returns preceding element
	 */
	public void testFloorKey() {
		MultiversionNavigableMap q = map5();
		Object e1 = q.floorKey(three);
		assertEquals(three, e1);

		Object e2 = q.floorKey(six);
		assertEquals(five, e2);

		Object e3 = q.floorKey(one);
		assertEquals(one, e3);

		Object e4 = q.floorKey(zero);
		assertNull(e4);
	}

	/**
	 * ceilingKey returns next element
	 */
	public void testCeilingKey() {
		MultiversionNavigableMap q = map5();
		Object e1 = q.ceilingKey(three);
		assertEquals(three, e1);

		Object e2 = q.ceilingKey(zero);
		assertEquals(one, e2);

		Object e3 = q.ceilingKey(five);
		assertEquals(five, e3);

		Object e4 = q.ceilingKey(six);
		assertNull(e4);
	}

	/**
	 * pollFirstEntry returns entries in order
	 */
//    public void testPollFirstEntry() {
//        MultiversionNavigableMap map = map5();
//        Map.Entry e = map.pollFirstEntry();
//        assertEquals(one, e.getKey());
//        assertEquals("A", e.getValue());
//        e = map.pollFirstEntry();
//        assertEquals(two, e.getKey());
//        map.put(one, "A");
//        e = map.pollFirstEntry();
//        assertEquals(one, e.getKey());
//        assertEquals("A", e.getValue());
//        e = map.pollFirstEntry();
//        assertEquals(three, e.getKey());
//        map.remove(four);
//        e = map.pollFirstEntry();
//        assertEquals(five, e.getKey());
//        try {
//            e.setValue("A");
//            shouldThrow();
//        } catch (UnsupportedOperationException success) {}
//        e = map.pollFirstEntry();
//        assertNull(e);
//    }

	/**
	 * pollLastEntry returns entries in order
	 */
//    public void testPollLastEntry() {
//        MultiversionNavigableMap map = map5();
//        Map.Entry e = map.pollLastEntry();
//        assertEquals(five, e.getKey());
//        assertEquals("E", e.getValue());
//        e = map.pollLastEntry();
//        assertEquals(four, e.getKey());
//        map.put(five, "E");
//        e = map.pollLastEntry();
//        assertEquals(five, e.getKey());
//        assertEquals("E", e.getValue());
//        e = map.pollLastEntry();
//        assertEquals(three, e.getKey());
//        map.remove(two);
//        e = map.pollLastEntry();
//        assertEquals(one, e.getKey());
//        try {
//            e.setValue("E");
//            shouldThrow();
//        } catch (UnsupportedOperationException success) {}
//        e = map.pollLastEntry();
//        assertNull(e);
//    }

	/**
	 * size returns the correct values
	 */
	public void testSize() {
		MultiversionNavigableMap map = map5();
		MultiversionNavigableMap empty = mapEmpty();
		assertEquals(0, empty.size());
		assertEquals(5, map.size());
	}

	/**
	 * toString contains toString of elements
	 */
	public void testToString() {
		MultiversionNavigableMap map = map5();
		String s = map.toString();
		for (int i = 1; i <= 5; ++i) {
			assertTrue(s.contains(String.valueOf(i)));
		}
	}

	// Exception tests

	/**
	 * get(null) of nonempty map throws NPE
	 */
	public void testGet_NullPointerException() {
		MultiversionNavigableMap c = mapEmpty();
		try {
			c.get(null);
			shouldThrow();
		} catch (NullPointerException success) {
		}
	}

	/**
	 * containsKey(null) of nonempty map throws NPE
	 */
	public void testContainsKey_NullPointerException() {
		MultiversionNavigableMap c = mapEmpty();
		try {
			c.containsKey(null);
			shouldThrow();
		} catch (NullPointerException success) {
		}
	}

	/**
	 * containsValue(null) throws NPE
	 */
//	public void testContainsValue_NullPointerException() {
//		MultiversionNavigableMap c = map5();
//		try {
//			c.containsValue(null);
//			shouldThrow();
//		} catch (NullPointerException success) {
//		}
//	}

	/**
	 * put(null,x) throws NPE
	 */
	public void testPut1_NullPointerException() {
		MultiversionNavigableMap c = map5();
		try {
			c.put(null, "whatever");
			shouldThrow();
		} catch (NullPointerException success) {
		}
	}

//    /**
//     * putIfAbsent(null, x) throws NPE
//     */
//    public void testPutIfAbsent1_NullPointerException() {
//        MultiversionNavigableMap c = map5();
//        try {
//            c.putIfAbsent(null, "whatever");
//            shouldThrow();
//        } catch (NullPointerException success) {}
//    }

//    /**
//     * replace(null, x) throws NPE
//     */
//    public void testReplace_NullPointerException() {
//        MultiversionNavigableMap c = map5();
//        try {
//            c.replace(null, "whatever");
//            shouldThrow();
//        } catch (NullPointerException success) {}
//    }

//    /**
//     * replace(null, x, y) throws NPE
//     */
//    public void testReplaceValue_NullPointerException() {
//        MultiversionNavigableMap c = map5();
//        try {
//            c.replace(null, one, "whatever");
//            shouldThrow();
//        } catch (NullPointerException success) {}
//    }

	/**
	 * remove(null) throws NPE
	 */
	public void testRemove1_NullPointerException() {
		MultiversionNavigableMap c = map5();
//		c.put("sadsdf", "asdads");
		try {
			c.remove(null);
			shouldThrow();
		} catch (NullPointerException success) {
		}
	}

//    /**
//     * remove(null, x) throws NPE
//     */
//    public void testRemove2_NullPointerException() {
//        MultiversionNavigableMap c = new MultiversionNavigableMap();
//        c.put("sadsdf", "asdads");
//        try {
//            c.remove(null, "whatever");
//            shouldThrow();
//        } catch (NullPointerException success) {}
//    }

//    /**
//     * remove(x, null) returns false
//     */
//    public void testRemove3() {
//        MultiversionNavigableMap c = new MultiversionNavigableMap();
//        c.put("sadsdf", "asdads");
//        assertFalse(c.remove("sadsdf", null));
//    }

//    /**
//     * A cloned map equals original
//     */
//    public void testClone() {
//        MultiversionNavigableMap x = map5();
//        MultiversionNavigableMap y = x.clone();
//
//        assertNotSame(x, y);
//        assertEquals(x.size(), y.size());
//        assertEquals(x.toString(), y.toString());
//        assertEquals(x, y);
//        assertEquals(y, x);
//        y.clear();
//        assertTrue(y.isEmpty());
//        assertFalse(x.equals(y));
//    }

//    /**
//     * A deserialized/reserialized map equals original
//     */
//    public void testSerialization() throws Exception {
//        NavigableMap x = map5();
//        NavigableMap y = serialClone(x);
//
//        assertNotSame(x, y);
//        assertEquals(x.size(), y.size());
//        assertEquals(x.toString(), y.toString());
//        assertEquals(x, y);
//        assertEquals(y, x);
//        y.clear();
//        assertTrue(y.isEmpty());
//        assertFalse(x.equals(y));
//    }
//
	/**
	 * subMap returns map with keys in requested range
	 */
	public void testSubMapContents() {
		MultiversionNavigableMap map = map5();
		NavigableMap sm = map.subMap(two, true, four, false);
		assertEquals(two, sm.firstKey());
		assertEquals(three, sm.lastKey());
		assertEquals(2, sm.size());
		assertFalse(sm.containsKey(one));
		assertTrue(sm.containsKey(two));
		assertTrue(sm.containsKey(three));
		assertFalse(sm.containsKey(four));
		assertFalse(sm.containsKey(five));
		Iterator i = sm.keySet().iterator();
		Object k;
		k = (Integer) (i.next());
		assertEquals(two, k);
		k = (Integer) (i.next());
		assertEquals(three, k);
		assertFalse(i.hasNext());
		Iterator r = sm.descendingKeySet().iterator();
		k = (Integer) (r.next());
		assertEquals(three, k);
		k = (Integer) (r.next());
		assertEquals(two, k);
		assertFalse(r.hasNext());

		Iterator j = sm.keySet().iterator();
		j.next();
//        j.remove();
//        assertFalse(map.containsKey(two));
//        assertEquals(4, map.size());
//        assertEquals(1, sm.size());
//        assertEquals(three, sm.firstKey());
//        assertEquals(three, sm.lastKey());
//        assertEquals("C", sm.remove(three));
//        assertTrue(sm.isEmpty());
//        assertEquals(3, map.size());
	}

	public void testSubMapContents2() {
		MultiversionNavigableMap map = map5();
		NavigableMap sm = map.subMap(two, true, three, false);
		assertEquals(1, sm.size());
		assertEquals(two, sm.firstKey());
		assertEquals(two, sm.lastKey());
		assertFalse(sm.containsKey(one));
		assertTrue(sm.containsKey(two));
		assertFalse(sm.containsKey(three));
		assertFalse(sm.containsKey(four));
		assertFalse(sm.containsKey(five));
		Iterator i = sm.keySet().iterator();
		Object k;
		k = (Integer) (i.next());
		assertEquals(two, k);
		assertFalse(i.hasNext());
		Iterator r = sm.descendingKeySet().iterator();
		k = (Integer) (r.next());
		assertEquals(two, k);
		assertFalse(r.hasNext());

		Iterator j = sm.keySet().iterator();
		j.next();
//        j.remove();
//        assertFalse(map.containsKey(two));
//        assertEquals(4, map.size());
//        assertEquals(0, sm.size());
//        assertTrue(sm.isEmpty());
//        assertSame(sm.remove(three), null);
//        assertEquals(4, map.size());
	}

	/**
	 * headMap returns map with keys in requested range
	 */
	public void testHeadMapContents() {
		MultiversionNavigableMap map = map5();
		NavigableMap sm = map.headMap(four, false);
		assertTrue(sm.containsKey(one));
		assertTrue(sm.containsKey(two));
		assertTrue(sm.containsKey(three));
		assertFalse(sm.containsKey(four));
		assertFalse(sm.containsKey(five));
		Iterator i = sm.keySet().iterator();
		Object k;
		k = (Integer) (i.next());
		assertEquals(one, k);
		k = (Integer) (i.next());
		assertEquals(two, k);
		k = (Integer) (i.next());
		assertEquals(three, k);
		assertFalse(i.hasNext());
//        sm.clear();
//        assertTrue(sm.isEmpty());
//        assertEquals(2, map.size());
//        assertEquals(four, map.firstKey());
	}

	/**
	 * tailMap returns map with keys in requested range
	 */
	public void testTailMapContents() {
		MultiversionNavigableMap map = map5();
		NavigableMap sm = map.tailMap(two, true);
		assertFalse(sm.containsKey(one));
		assertTrue(sm.containsKey(two));
		assertTrue(sm.containsKey(three));
		assertTrue(sm.containsKey(four));
		assertTrue(sm.containsKey(five));
		Iterator i = sm.keySet().iterator();
		Object k;
		k = (Integer) (i.next());
		assertEquals(two, k);
		k = (Integer) (i.next());
		assertEquals(three, k);
		k = (Integer) (i.next());
		assertEquals(four, k);
		k = (Integer) (i.next());
		assertEquals(five, k);
		assertFalse(i.hasNext());
		Iterator r = sm.descendingKeySet().iterator();
		k = (Integer) (r.next());
		assertEquals(five, k);
		k = (Integer) (r.next());
		assertEquals(four, k);
		k = (Integer) (r.next());
		assertEquals(three, k);
		k = (Integer) (r.next());
		assertEquals(two, k);
		assertFalse(r.hasNext());

		Iterator ei = sm.entrySet().iterator();
		Map.Entry e;
		e = (Map.Entry) (ei.next());
		assertEquals(two, e.getKey());
		assertEquals("B", e.getValue());
		e = (Map.Entry) (ei.next());
		assertEquals(three, e.getKey());
		assertEquals("C", e.getValue());
		e = (Map.Entry) (ei.next());
		assertEquals(four, e.getKey());
		assertEquals("D", e.getValue());
		e = (Map.Entry) (ei.next());
		assertEquals(five, e.getKey());
		assertEquals("E", e.getValue());
		assertFalse(i.hasNext());

		NavigableMap ssm = sm.tailMap(four, true);
		assertEquals(four, ssm.firstKey());
		assertEquals(five, ssm.lastKey());
//        assertEquals("D", ssm.remove(four));
//        assertEquals(1, ssm.size());
//        assertEquals(3, sm.size());
//        assertEquals(4, map.size());
	}

//	FIX
//	public void testSubMapContentsVersions() {
//		var pair = map5Versions();
//		MultiversionNavigableMap map = pair.first;
//		Map<Integer, Long> versionTimeMap = pair.second;
//		
//		Map<Integer, NavigableMap<Integer, String>> versionToContentsMap = versionToKeysMap();
//		int min = 1; // versionToContentsMap.entrySet().stream().map(x ->
//						// x.getValue().keySet().stream().mapToInt(x ->
//						// x).min().orElseThrow(NoSuchElementException::new)));
//		int max = 11;
//		boolean ascending = true;
//
//		for (var e : versionToContentsMap.entrySet()) {
//			int version = e.getKey();
//			long time = versionTimeMap.get(version);
////			System.out.println("VERSION: " + version);
//			NavigableMap<Integer, String> keyValuePairs = e.getValue();
//			var snapshot = (MultiversionNavigableMap<Integer, String>) map.snapshot(time);
//
//			checkVersionSubMap(min, max, ascending, keyValuePairs, snapshot);
//
//			for (int i = 0; i < 10; i++) {
//				int from = min + rnd.nextInt((max - min) / 2);
//				int to = max - rnd.nextInt((max - min) / 2);
//				boolean fromInclusive = rnd.nextBoolean();
//				boolean toInclusive = rnd.nextBoolean();
//
//				NavigableMap<Integer, String> subKeyValuePairs = keyValuePairs.subMap(from, fromInclusive, to,
//						toInclusive);
//				MultiversionNavigableMap<Integer, String> subSnapshot = snapshot.subMap(from, fromInclusive, to,
//						toInclusive);
//				// var<Integer, String> subSnapshot = sub(from, fromInclusive, to, toInclusive);
//
//				// System.out.println(from + " " + to + " " + fromInclusive + " " +
//				// toInclusive);
//
//				checkVersionSubMap(min, max, ascending, subKeyValuePairs, subSnapshot);
//			}
//		}
//	}

	private void checkVersionSubMap(int min, int max, boolean ascending, NavigableMap<Integer, String> keyValuePairs,
			MultiversionNavigableMap<Integer, String> snapshot) {
		boolean debug = false;
		
		if (debug) {
			System.out.println("expected: " + keyValuePairs.toString());
			System.out.println("actual: " + snapshot.toString());

			System.out.println("Content: ");
			for (var p : keyValuePairs.entrySet()) {
				int key = p.getKey();
				String value = p.getValue();
				System.out.println("* " + key + " : " + value);
			}
			System.out.println("-- end");
		}

		for (var p : keyValuePairs.entrySet()) {
			int key = p.getKey();
			String value = p.getValue();
			String valFromSnapshot = snapshot.get(key);
			if (debug)
				System.out.format("* %d : %s -> %s\n", key, value, valFromSnapshot);
			
			assertEquals(value, valFromSnapshot);
		}

		assertEquals(keyValuePairs.size(), snapshot.size());

		int size = 0;
		for (int i = min; i <= max; i++) {
			boolean ref = keyValuePairs.containsKey(i);
			assertEquals(ref, snapshot.containsKey(i));
			if (ref)
				size++;
		}
		assertEquals(size, snapshot.size());

		// Test contents using contains keySet iterator
		int size2 = 0;
		int previousKey = -1;
		for (Integer key : snapshot.keySet()) {
			assertTrue(snapshot.get(key) != null);
			size2++;
			assertTrue(previousKey < 0 || (ascending ? key - previousKey > 0 : key - previousKey < 0));
			previousKey = key;
		}
		assertEquals(size2, size);

		// Test navigation ops
		for (int key = min - 1; key <= max + 1; key++) {
			Integer expected = keyValuePairs.lowerKey(key);
			Integer actual = snapshot.lowerKey(key);
			if (expected != null)
				assertEq(actual, expected);
			else
				assertNull(expected);

			expected = keyValuePairs.floorKey(key);
			actual = snapshot.floorKey(key);
			if (expected != null)
				assertEq(actual, expected);
			else
				assertNull(expected);

			expected = keyValuePairs.higherKey(key);
			actual = snapshot.higherKey(key);
			if (expected != null)
				assertEq(actual, expected);
			else
				assertNull(expected);

			expected = keyValuePairs.ceilingKey(key);
			actual = snapshot.ceilingKey(key);
			if (expected != null)
				assertEq(actual, expected);
			else
				assertNull(expected);
		}

		// Test extrema
		boolean throwsException = false;

		Integer expected = null;
		try {
			expected = keyValuePairs.firstKey();
		} catch (NoSuchElementException e) {
			throwsException = true;
		}
		if (throwsException) {
			try {
				snapshot.firstKey();
				shouldThrow();
			} catch (NoSuchElementException e) {
			}
		} else {
			assertEq(snapshot.firstKey(), expected);
		}

		expected = null;
		try {
			expected = keyValuePairs.lastKey();
		} catch (NoSuchElementException e) {
			throwsException = true;
		}
		if (throwsException) {
			try {
				snapshot.lastKey();
				shouldThrow();
			} catch (NoSuchElementException e) {
			}
		} else {
			assertEq(snapshot.lastKey(), expected);
		}
	}

	Random rnd = new Random(111);
	BitSet bs;

	/**
	 * Submaps of submaps subdivide correctly
	 */
	public void testRecursiveSubMaps() throws Exception {
		int mapSize = expensiveTests ? 1000 : 100;
		Class cl = Jiffy.class;
		NavigableMap<Integer, Integer> map = newMap(cl);
		bs = new BitSet(mapSize);

		populate(map, mapSize);
		check(map, 0, mapSize - 1, true);
		check(map.descendingMap(), 0, mapSize - 1, false);

		mutateMap(map, 0, mapSize - 1);
		check(map, 0, mapSize - 1, true);
		check(map.descendingMap(), 0, mapSize - 1, false);

		bashSubMap(map.subMap(0, true, mapSize, false), 0, mapSize - 1, true);
	}

	static NavigableMap<Integer, Integer> newMap(Class cl) throws Exception {
		NavigableMap<Integer, Integer> result = (NavigableMap<Integer, Integer>) cl.getConstructor().newInstance();
		assertEquals(0, result.size());
		assertFalse(result.keySet().iterator().hasNext());
		return result;
	}

	void populate(NavigableMap<Integer, Integer> map, int limit) {
		for (int i = 0, n = 2 * limit / 3; i < n; i++) {
			int key = rnd.nextInt(limit);
			put(map, key);
		}
	}

	void mutateMap(NavigableMap<Integer, Integer> map, int min, int max) {
		int size = map.size();
		int rangeSize = max - min + 1;

//        System.out.println("START");
//        System.out.println(map.size());
//        
//        for (Iterator<Integer> it = map.keySet().iterator(); it.hasNext(); ) {
//        	System.out.println(it.next());
//        }

		// Remove a bunch of entries directly
		for (int i = 0, n = rangeSize / 2; i < n; i++) {
			remove(map, min - 5 + rnd.nextInt(rangeSize + 10));
		}

		// Remove a bunch of entries with iterator
//        for (Iterator<Integer> it = map.keySet().iterator(); it.hasNext(); ) {
//            if (rnd.nextBoolean()) {
//                bs.clear(it.next());
//                it.remove();
//            }
//        }

		// Add entries till we're back to original size
		while (map.size() < size) {
			int key = min + rnd.nextInt(rangeSize);
			assertTrue(key >= min && key <= max);
			put(map, key);
		}

//        for (Iterator<Integer> it = map.keySet().iterator(); it.hasNext(); ) {
//        	System.out.println(it.next());
//        }
//        
//        System.out.println("STOP");
//        System.out.println(map.size());
	}

	void mutateSubMap(NavigableMap<Integer, Integer> map, int min, int max) {
		int size = map.size();
		int rangeSize = max - min + 1;

		// Remove a bunch of entries directly
		for (int i = 0, n = rangeSize / 2; i < n; i++) {
			remove(map, min - 5 + rnd.nextInt(rangeSize + 10));
		}

		// Remove a bunch of entries with iterator
		for (Iterator<Integer> it = map.keySet().iterator(); it.hasNext();) {
			if (rnd.nextBoolean()) {
				bs.clear(it.next());
				it.remove();
			}
		}

		// Add entries till we're back to original size
		while (map.size() < size) {
			int key = min - 5 + rnd.nextInt(rangeSize + 10);
			if (key >= min && key <= max) {
				put(map, key);
			} else {
				try {
					map.put(key, 2 * key);
					shouldThrow();
				} catch (IllegalArgumentException success) {
				}
			}
		}
	}

	void put(NavigableMap<Integer, Integer> map, int key) {
		if (map.put(key, 2 * key) == null)
			bs.set(key);
	}

	void remove(NavigableMap<Integer, Integer> map, int key) {
		if (map.remove(key) != null)
			bs.clear(key);
	}

	void bashSubMap(NavigableMap<Integer, Integer> map, int min, int max, boolean ascending) {
		check(map, min, max, ascending);
		check(map.descendingMap(), min, max, !ascending);

		// mutateSubMap(map, min, max);
		check(map, min, max, ascending);
		check(map.descendingMap(), min, max, !ascending);

		// Recurse
		if (max - min < 2)
			return;
		int midPoint = (min + max) / 2;

		// headMap - pick direction and endpoint inclusion randomly
		boolean incl = rnd.nextBoolean();
		NavigableMap<Integer, Integer> hm = map.headMap(midPoint, incl);
		if (ascending) {
			if (rnd.nextBoolean())
				bashSubMap(hm, min, midPoint - (incl ? 0 : 1), true);
			else
				bashSubMap(hm.descendingMap(), min, midPoint - (incl ? 0 : 1), false);
		} else {
			if (rnd.nextBoolean())
				bashSubMap(hm, midPoint + (incl ? 0 : 1), max, false);
			else
				bashSubMap(hm.descendingMap(), midPoint + (incl ? 0 : 1), max, true);
		}

		// tailMap - pick direction and endpoint inclusion randomly
		incl = rnd.nextBoolean();
		NavigableMap<Integer, Integer> tm = map.tailMap(midPoint, incl);
		if (ascending) {
			if (rnd.nextBoolean())
				bashSubMap(tm, midPoint + (incl ? 0 : 1), max, true);
			else
				bashSubMap(tm.descendingMap(), midPoint + (incl ? 0 : 1), max, false);
		} else {
			if (rnd.nextBoolean()) {
				bashSubMap(tm, min, midPoint - (incl ? 0 : 1), false);
			} else {
				bashSubMap(tm.descendingMap(), min, midPoint - (incl ? 0 : 1), true);
			}
		}

		// subMap - pick direction and endpoint inclusion randomly
		int rangeSize = max - min + 1;
		int[] endpoints = new int[2];
		endpoints[0] = min + rnd.nextInt(rangeSize);
		endpoints[1] = min + rnd.nextInt(rangeSize);
		Arrays.sort(endpoints);
		boolean lowIncl = rnd.nextBoolean();
		boolean highIncl = rnd.nextBoolean();
		if (ascending) {
			NavigableMap<Integer, Integer> sm = map.subMap(endpoints[0], lowIncl, endpoints[1], highIncl);
			if (rnd.nextBoolean())
				bashSubMap(sm, endpoints[0] + (lowIncl ? 0 : 1), endpoints[1] - (highIncl ? 0 : 1), true);
			else
				bashSubMap(sm.descendingMap(), endpoints[0] + (lowIncl ? 0 : 1), endpoints[1] - (highIncl ? 0 : 1),
						false);
		} else {
			NavigableMap<Integer, Integer> sm = map.subMap(endpoints[1], highIncl, endpoints[0], lowIncl);
			if (rnd.nextBoolean())
				bashSubMap(sm, endpoints[0] + (lowIncl ? 0 : 1), endpoints[1] - (highIncl ? 0 : 1), false);
			else
				bashSubMap(sm.descendingMap(), endpoints[0] + (lowIncl ? 0 : 1), endpoints[1] - (highIncl ? 0 : 1),
						true);
		}
	}

	/**
	 * min and max are both inclusive. If max < min, interval is empty.
	 */
	void check(NavigableMap<Integer, Integer> map, final int min, final int max, final boolean ascending) {
		class ReferenceSet {
			int lower(int key) {
				return ascending ? lowerAscending(key) : higherAscending(key);
			}

			int floor(int key) {
				return ascending ? floorAscending(key) : ceilingAscending(key);
			}

			int ceiling(int key) {
				return ascending ? ceilingAscending(key) : floorAscending(key);
			}

			int higher(int key) {
				return ascending ? higherAscending(key) : lowerAscending(key);
			}

			int first() {
				return ascending ? firstAscending() : lastAscending();
			}

			int last() {
				return ascending ? lastAscending() : firstAscending();
			}

			int lowerAscending(int key) {
				return floorAscending(key - 1);
			}

			int floorAscending(int key) {
				if (key < min)
					return -1;
				else if (key > max)
					key = max;

				// BitSet should support this! Test would run much faster
				while (key >= min) {
					if (bs.get(key))
						return key;
					key--;
				}
				return -1;
			}

			int ceilingAscending(int key) {
				if (key < min)
					key = min;
				else if (key > max)
					return -1;
				int result = bs.nextSetBit(key);
				return result > max ? -1 : result;
			}

			int higherAscending(int key) {
				return ceilingAscending(key + 1);
			}

			private int firstAscending() {
				int result = ceilingAscending(min);
				return result > max ? -1 : result;
			}

			private int lastAscending() {
				int result = floorAscending(max);
				return result < min ? -1 : result;
			}
		}
		ReferenceSet rs = new ReferenceSet();

		// Test contents using containsKey
		int size = 0;
		for (int i = min; i <= max; i++) {
			boolean bsContainsI = bs.get(i);
			// System.out.println("i: " + i + " " + bsContainsI + " " + map.containsKey(i));
			assertEquals(bsContainsI, map.containsKey(i));
			if (bsContainsI)
				size++;
		}
		assertEquals(size, map.size());

		// Test contents using contains keySet iterator
		int size2 = 0;
		int previousKey = -1;
		for (int key : map.keySet()) {
			assertTrue(bs.get(key));
			size2++;
			assertTrue(previousKey < 0 || (ascending ? key - previousKey > 0 : key - previousKey < 0));
			previousKey = key;
		}
		assertEquals(size2, size);

		// Test navigation ops
		for (int key = min - 1; key <= max + 1; key++) {
			assertEq(map.lowerKey(key), rs.lower(key));
			assertEq(map.floorKey(key), rs.floor(key));
			assertEq(map.higherKey(key), rs.higher(key));
			assertEq(map.ceilingKey(key), rs.ceiling(key));
		}

		// Test extrema
		if (map.size() != 0) {
			assertEq(map.firstKey(), rs.first());
			assertEq(map.lastKey(), rs.last());
		} else {
			assertEq(rs.first(), -1);
			assertEq(rs.last(), -1);
			try {
				map.firstKey();
				shouldThrow();
			} catch (NoSuchElementException success) {
			}
			try {
				map.lastKey();
				shouldThrow();
			} catch (NoSuchElementException success) {
			}
		}
	}

	static void assertEq(Integer i, int j) {
		if (i == null)
			assertEquals(j, -1);
		else
			assertEquals((int) i, j);
	}

	static boolean eq(Integer i, int j) {
		return (i == null) ? j == -1 : i == j;
	}

	public void testRelationalOperators() {
//		if (1 > 0)
//			return;
//		
		Random random = new Random(42);

		int maxElements = 100;
		for (int i = 1; i <= maxElements; i++) {
			var map = mapEmpty();
			TreeMap<Integer, String> controlMap = new TreeMap<>();

			int removeCount = 0;
			for (int j = 0; j < i; j++) {
//				System.out.println("# " + i + " " + j);

				int key = random.nextInt(maxElements * 2);
				boolean remove = random.nextInt(3) == 0;
				if (remove) {
					Object actual = map.remove(key);
					Object expected = controlMap.remove(key);
					assertEquals(expected, actual);
					if (expected != null) {
//						System.out.println("removing: " + key);
						removeCount++;
					}
				} else {
//					if (i == 6 && j == 5)
//						System.out.println("here");
					String value = "" + key;
					Object actual = map.put(key, value);
					Object expected = controlMap.put(key, value);
					assertEquals(expected, actual);
				}
				// System.out.println(maxElements + "\t" +
				// ((HeavyMvSkipListMap)map).getHeavyNodesStatistics());
			}

//			System.out.println(map.size() + " " + controlMap.size() + " removeCount: " + removeCount);
//			System.out.println(controlMap.toString());

			List<Map.Entry<Integer, String>> list = new ArrayList<>();
			for (var e : map.entrySet())
				list.add((Entry<Integer, String>) e);
//			System.out.println(list);

			for (int j = 0; j < maxElements; j++) {
				String expectedStr = (String) controlMap.get(j);
				String actualStr = (String) map.get(j);
				assertEquals(expectedStr, actualStr);
			}

			for (int j = 0; j < maxElements; j++) {
//				System.out.println("j: " + j);
				Integer expected = (Integer) controlMap.lowerKey(j);
				Integer actual = (Integer) map.lowerKey(j);
				assertEquals(expected, actual);

				expected = (Integer) controlMap.higherKey(j);
				actual = (Integer) map.higherKey(j);
				assertEquals(expected, actual);

				expected = (Integer) controlMap.floorKey(j);
				actual = (Integer) map.floorKey(j);
				assertEquals(expected, actual);

				expected = (Integer) controlMap.ceilingKey(j);
				actual = (Integer) map.ceilingKey(j);
				assertEquals(expected, actual);

				var expectedEntry = controlMap.lowerEntry(j);
				var actualEntry = map.lowerEntry(j);
				assertEquals(expectedEntry, actualEntry);

				expectedEntry = controlMap.higherEntry(j);
				actualEntry = map.higherEntry(j);
				assertEquals(expectedEntry, actualEntry);

				expectedEntry = controlMap.floorEntry(j);
				actualEntry = map.floorEntry(j);
				assertEquals(expectedEntry, actualEntry);

				expectedEntry = controlMap.ceilingEntry(j);
				actualEntry = map.ceilingEntry(j);
				assertEquals(expectedEntry, actualEntry);
			}
		}
	}

	public void testMergeWhenMaxSize3() {
		var map = map5();
		map.remove(three);
		map.remove(five);
		map.remove(four);
		assertEquals("B", map.get(two));
	}
}
