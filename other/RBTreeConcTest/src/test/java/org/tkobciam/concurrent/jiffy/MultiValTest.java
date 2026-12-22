package org.tkobciam.concurrent.jiffy;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Map;
import java.util.NavigableMap;
import java.util.Random;
import java.util.TreeSet;

import org.tkobciam.concurrent.jiffy.Batch;
import org.tkobciam.concurrent.jiffy.BulkMultiVal;
import org.tkobciam.concurrent.jiffy.MultiVal;
import org.tkobciam.concurrent.jiffy.SingleMultiVal;
import org.tkobciam.utils.Pair;

import junit.framework.Test;

public class MultiValTest extends JSR166TestCase {

	public static void main(String[] args) {
		main(suite(), args);
	}

	public static Test suite() {
		class Implementation implements MapImplementation {
			public Class<?> klazz() {
				return SingleMultiVal.class;
			}

			public Map emptyMap() {
				return null;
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

		return newTestSuite(MultiValTest.class, MapTest.testSuite(new Implementation()));
	}

	public static final Integer zero = new Integer(0);
	public static final Integer one = new Integer(1);
	public static final Integer two = new Integer(2);
	public static final Integer three = new Integer(3);
	public static final Integer four = new Integer(4);
	public static final Integer five = new Integer(5);
	public static final Integer six = new Integer(6);
	public static final Integer seven = new Integer(7);
	public static final Integer eight = new Integer(8);
	public static final Integer nine = new Integer(9);
	public static final Integer ten = new Integer(10);
	public static final Integer eleven = new Integer(11);

	private static SingleMultiVal multiValEmpty() {
		return new SingleMultiVal<>(true);
	}

	private static SingleMultiVal multiVal5() {
		SingleMultiVal mv = multiValEmpty();
		mv = mv.add(four, "four");
		mv = mv.add(seven, "seven");
		mv = mv.add(two, "two");
		mv = mv.add(ten, "ten");
		mv = mv.add(nine, "nine");
		return mv;
	}

	private static BulkMultiVal bulkMultiVal5() {
		List<MultiVal> allMultiVals = new ArrayList();

		SingleMultiVal mv = multiValEmpty();
		mv = mv.add(2, "2");
		mv = mv.add(5, "5");
		mv = mv.add(9, "9");
		mv = mv.add(10, "10");
		mv = mv.add(11, "11");
		allMultiVals.add(mv);

		mv = multiValEmpty();
		mv = mv.add(15, "15");
		mv = mv.add(17, "17");
		allMultiVals.add(mv);

		mv = multiValEmpty();
		mv = mv.add(20, "20");
		allMultiVals.add(mv);

		mv = multiValEmpty();
		mv = mv.add(22, "22");
		mv = mv.add(25, "25");
		mv = mv.add(26, "26");
		mv = mv.add(30, "30");
		mv = mv.add(31, "31");
		allMultiVals.add(mv);

		mv = multiValEmpty();
		mv = mv.add(42, "42");
		mv = mv.add(45, "45");
		mv = mv.add(46, "46");
		mv = mv.add(50, "50");
		mv = mv.add(51, "51");
		allMultiVals.add(mv);

		return new BulkMultiVal((a, b) -> ((Integer) a).compareTo((Integer) b), allMultiVals, true);
	}

	private static MultiVal bulkMultiVal5Equivalent() {
		SingleMultiVal mv = multiValEmpty();
		mv = mv.add(2, "2");
		mv = mv.add(5, "5");
		mv = mv.add(9, "9");
		mv = mv.add(10, "10");
		mv = mv.add(11, "11");

		mv = mv.add(15, "15");
		mv = mv.add(17, "17");

		mv = mv.add(20, "20");

		mv = mv.add(22, "22");
		mv = mv.add(25, "25");
		mv = mv.add(26, "26");
		mv = mv.add(30, "30");
		mv = mv.add(31, "31");

		mv = mv.add(42, "42");
		mv = mv.add(45, "45");
		mv = mv.add(46, "46");
		mv = mv.add(50, "50");
		mv = mv.add(51, "51");

		return mv;
	}

	private static String[] multiVal5Values() {
		return new String[] { "two", "four", "seven", "nine", "ten" };
	}

	public void testAdd() {
		SingleMultiVal mv = multiValEmpty();
		SingleMultiVal newMv = mv.add(three, "three");
		newMv = newMv.add(one, "one");
		newMv = newMv.add(four, "four");

		assertEquals(3, newMv.size());
		assertEquals("one", newMv.get(one));
		assertEquals("three", newMv.get(three));
		assertEquals("four", newMv.get(four));
		assertEquals(null, newMv.get(five));
	}

	public void testOrder() {
		SingleMultiVal mv = multiVal5();
		assertTrue(checkOrder(mv));
		mv = mv.add(five, "five");
		mv = mv.add(one, "one");
		mv = mv.add(three, "three");
		mv = mv.add(eleven, "eleven");

		assertTrue(checkOrder(mv));
	}

	public void testReplace() {
		SingleMultiVal mv = multiVal5();
		mv = mv.add(seven, "sevenseven");
		mv = mv.add(eleven, "eleveneleven");
		mv = mv.add(one, "oneone");
		mv = mv.add(two, "twotwo");

		assertEquals("oneone", mv.get(one));
		assertEquals("twotwo", mv.get(two));
		assertEquals("four", mv.get(four));
		assertEquals("sevenseven", mv.get(seven));
		assertEquals("nine", mv.get(nine));
		assertEquals("ten", mv.get(ten));
		assertEquals("eleveneleven", mv.get(eleven));
		assertEquals(7, mv.size());
		assertTrue(checkOrder(mv));
	}

	public void testRemove() {
		SingleMultiVal mv = multiVal5();
		mv = mv.remove(four);
		mv = mv.remove(eight);
		mv = mv.remove(ten);
		assertEquals(3, mv.size());
	}

	public void testEmpty() {
		SingleMultiVal mv = multiValEmpty();
		assertEquals(0, mv.size());
		assertEquals(null, mv.get(three));
	}

	public void testAddAndSplit() {
		SingleMultiVal mv = multiVal5();
		int key = one;
		String value = "one";
		int index = mv.indexOfKeyInMultiVal(key);
		var pair = mv.addAndSplit(key, value, index);

	}

	private boolean checkOrder(SingleMultiVal mv) {
		if (mv.getKeys() == null)
			return true;

		Object[] keysCopy = Arrays.copyOf(mv.getKeys(), mv.getKeys().length);
		Arrays.sort(keysCopy);
		return Arrays.equals(mv.getKeys(), keysCopy);
	}

	static final int EQ = 1; // Used only in conjunction with GT or LT
	static final int LT = 2;
	static final int GT = 0; // Actually c)hecked as !LT

	public void testRelationalOperators() {
		for (int i = 0; i < 11; i++) {
			SingleMultiVal mv = multiVal5();
			TreeSet<Integer> allElements = new TreeSet<>();
			for (var e : mv.getKeys())
				allElements.add((Integer) e);

			int index = mv.indexOfKeyInMultiVal(i, LT);
			Integer expected = index == -1 ? null : (Integer) mv.getByIndex(index).getKey();
			Integer actual = allElements.lower(i);
			assertEquals(expected, actual);

			index = mv.indexOfKeyInMultiVal(i, LT | EQ);
			expected = index == -1 ? null : (Integer) mv.getByIndex(index).getKey();
			actual = allElements.floor(i);
			assertEquals(expected, actual);

//			index = mv.indexOfKeyInMultiVal(i, EQ);
//			expected = index == -1 ? null : (Integer) mv.getByIndex(index).getKey();
//			actual = allElements.contains(i) ? i : null;
//			assertEquals(expected, actual);

			index = mv.indexOfKeyInMultiVal(i, GT | EQ);
			expected = index == -1 ? null : (Integer) mv.getByIndex(index).getKey();
			actual = allElements.ceiling(i);
			assertEquals(expected, actual);

			index = mv.indexOfKeyInMultiVal(i, GT);
			expected = index == -1 ? null : (Integer) mv.getByIndex(index).getKey();
			actual = allElements.higher(i);
			assertEquals(expected, actual);
		}
	}

	public void testBulkFindShard() {
		BulkMultiVal bmv = bulkMultiVal5();
		for (int i = 0; i < 60; i++) {
			int shard = bmv.findShard(i);
			if (i < 15)
				assertEquals(0, shard);
			else if (i < 20)
				assertEquals(1, shard);
			else if (i < 22)
				assertEquals(2, shard);
			else if (i < 42)
				assertEquals(3, shard);
			else
				assertEquals(4, shard);
		}
	}

	public void testBulkIndexOfKey() {
		BulkMultiVal b = bulkMultiVal5();
		MultiVal mv = bulkMultiVal5Equivalent();
		for (int i = 0; i < (int) mv.lastKey() + 10; i++) {
			int index = b.indexOfKeyInMultiVal(i);
			int refIndex = mv.indexOfKeyInMultiVal(i);

			assertEquals(refIndex, index);
		}
	}

	public void testBulkIterators() {
		BulkMultiVal b = bulkMultiVal5();
		MultiVal mv = bulkMultiVal5Equivalent();

		var bi = b.iterator();
		var mvi = mv.iterator();

		while (mvi.hasNext()) {
			assertTrue(bi.hasNext());
			assertEquals(mvi.next(), bi.next());
		}

		bi = b.descendingIterator();
		mvi = mv.descendingIterator();

		while (mvi.hasNext()) {
			assertTrue(bi.hasNext());
			assertEquals(mvi.next(), bi.next());
		}

		for (int i = 0; i < (int) mv.lastKey(); i++) {
			bi = b.iterator(i);
			mvi = mv.iterator(i);

			while (mvi.hasNext()) {
				assertTrue(bi.hasNext());
				assertEquals(mvi.next(), bi.next());
			}
		}

		for (int i = 0; i < (int) mv.lastKey(); i++) {
			bi = b.descendingIterator(i);
			mvi = mv.descendingIterator(i);

			while (mvi.hasNext()) {
				assertTrue(bi.hasNext());
				assertEquals(mvi.next(), bi.next());
			}
		}
	}

	public void testIndices() {
		Random random = new Random(42);
		int trials = 10;
		int batchSize = 5;
		int maxVal = 13;

		for (int i = 0; i < trials; i++) {
			Batch<Integer, String> batch = new Batch<>();
			SingleMultiVal mv = multiVal5();
			for (int j = 0; j < batchSize; j++) {
				int key = random.nextInt(maxVal);
				String value = random.nextInt(2) == 0 ? null : "_" + key;
				batch.getMap().put(key, value);
			}

			int firstRelevantBatchKey = 0;

			int chosenKey = random.nextInt(batchSize);
			int counter = 0;
			for (var k : batch.getMap().keySet()) {
				if (counter == chosenKey) {
					firstRelevantBatchKey = k;
					break;
				}
			}
			
//          TODO arguments changed
//			Pair<NavigableMap<Integer, Integer>, Integer> pair = mv.indexOfKeysInMultiVal(batch, firstRelevantBatchKey);
//
//			for (var e : pair.first.entrySet()) {
//				assertEquals((int) mv.indexOfKeyInMultiVal(e.getKey()), (int) e.getValue());
//			}
		}
	}
}
