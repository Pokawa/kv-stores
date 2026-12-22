/*
 * DO NOT ALTER OR REMOVE COPYRIGHT NOTICES OR THIS FILE HEADER.
 *
 * This code is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 only, as
 * published by the Free Software Foundation.  Oracle designates this
 * particular file as subject to the "Classpath" exception as provided
 * by Oracle in the LICENSE file that accompanied this code.
 *
 * This code is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * version 2 for more details (a copy is included in the LICENSE file that
 * accompanied this code).
 *
 * You should have received a copy of the GNU General Public License version
 * 2 along with this work; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA.
 *
 * Please contact Oracle, 500 Oracle Parkway, Redwood Shores, CA 94065 USA
 * or visit www.oracle.com if you need additional information or have any
 * questions.
 */

/*
 * This file is available under and governed by the GNU General Public
 * License version 2 only, as published by the Free Software Foundation.
 * However, the following notice accompanied the original version of this
 * file:
 *
 * Written by Tadeusz Kobus and Maciej Kokocinski, as a modification
 * of java.util.concurrent.ConcurrentSkipListMap.
 *
 * The original implementation of ConcurrentSkipListMap was written by 
 * Doug Lea with assistance from members of JCP JSR-166 Expert Group 
 * and released to the public domain, as explained at  
 * http://creativecommons.org/publicdomain/zero/1.0/
 */

package org.tkobciam.concurrent.jiffy;

import java.util.Iterator;
import java.util.Map;

import org.tkobciam.concurrent.jiffy.SingleMultiVal.MultiValIndices;
import org.tkobciam.utils.Pair;

public interface MultiVal<K, V> {

	SingleMultiVal<K, V> clone();

	K firstKey();

	K lastKey();

	// Based on open JDK 8 code Arrays.binarySearch
	int indexOfKeyInMultiVal(K key);
	
	int indexOfKeyInMultiVal(K key, boolean fastPath);

	int indexOfKeyInMultiVal(K key, int rel);

	V get(K key);

	Map.Entry<K, V> getByIndex(int index);

	K getKeyByIndex(Integer index);
	
	V getValueByIndex(int index);

	SingleMultiVal<K, V> add(K key, V value);

	SingleMultiVal<K, V> add(K key, V value, int index);

	SingleMultiVal<K, V> remove(K key);

	SingleMultiVal<K, V> remove(K key, int index);

	int size();

	boolean containsKey(K key);

	Object[] getKeys();

	Object[] getValues();

	V firstValue();

	V lastValue();

	boolean containsValue(V value);

	Pair<MultiVal<K, V>, MultiVal<K, V>> addAndSplit(K key, V value, int index);

	Iterator<Map.Entry<K, V>> iterator();
	
	Iterator<Map.Entry<K, V>> iterator(int index);
	
	Iterator<Map.Entry<K, V>> descendingIterator();
	
	Iterator<Map.Entry<K, V>> descendingIterator(int index);
	
	String toString();

	MultiValIndices<K> indexOfKeysInMultiVal(Batch<K, V> batch, int indexOfFirstRelevantBatchKeyFromRight, K nodeKey);
	
	MultiVal<K, V> add(Batch<K, V> batch, MultiValIndices<K> indices);

	Pair<MultiVal<K, V>, MultiVal<K, V>> addAndSplit(Batch<K, V> batch, MultiValIndices<K> indices);
}