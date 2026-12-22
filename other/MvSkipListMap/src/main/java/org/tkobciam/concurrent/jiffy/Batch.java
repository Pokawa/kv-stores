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

import java.util.Arrays;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.Map;

public class Batch<K, V> {
	private Map<K, V> map = new LinkedHashMap<>();
	private HashMap<K, V> substitutedValuesMap = new HashMap<>();
	
	private K[] keys;
	private V[] values;

	public Batch() {
	}

	public Batch(Map<K, V> map) {
		put(map);
	}

	public Map<K, V> getMap() {
		return map;
	}
	
	public V put(K key, V value) {
		return map.put(key, value);
	}
	
	public V remove(K key) {
		return map.put(key, null);
	}

	public void put(Map<K, V> map) {
		this.map.putAll(map);
	}

	public void setSubstitutedValue(K key, V value) {
		substitutedValuesMap.put(key, value);
	}

	public Map<K, V> getSubstitutedValues() {
		return substitutedValuesMap;
	}

	public String toString() {
//		return "Batch: " + map.toString() + " " + Arrays.toString(keys) + " " + Arrays.toString(values);
		return String.format("[Batch: %s, keys: %s, values: %s]", map, Arrays.toString(keys), Arrays.toString(values));
	}

	public int mapSize() {
		return map.size();
	}

	public Map.Entry<K, V> mapOnlyEntry() {
		assert map.size() == 1;
		return map.entrySet().iterator().next();
	}

	public int size() {
		return keys.length;
	}

	public K lastKey() {
		assert keys.length > 0;

		return keys[keys.length - 1];
	}

	public K lowerKey(K key) {
		int index = Arrays.binarySearch(keys, key);

		int insPoint = index >= 0 ? index : -index - 1;
		if (insPoint > 0)
			return keys[insPoint - 1];
		return null;
	}
	
//	public int indexOfLowerKey(K key) {
//		int index = Arrays.binarySearch(keys, key);
//
//		int insPoint = index >= 0 ? index : -index - 1;
//		if (insPoint > 0)
//			return insPoint - 1;
//		return -1;
//	}

	@SuppressWarnings("unchecked")
	public void prepare() {
		keys = (K[]) map.keySet().toArray();
		Arrays.sort(keys);
		values = (V[]) (new Object[keys.length]);
		for (int i = 0; i < keys.length; i++) {
			K k = keys[i];
			values[i] = map.get(k);
		}
	}

	public int getKeyIndex(K key) {
		return Arrays.binarySearch(keys, key);
	}

	public K getKeyByIndex(int index) {
		return keys[index];
	}

	public V getValueByIndex(int index) {
		return values[index];
	}

	public int ceilingKeyIndex(K key) {
		int index = Arrays.binarySearch(keys, key);
		if (index >= 0)
			return index;
		return -index - 1;
	}
	
	// For tests only, we want to map to be const.
	public Batch(HashMap<K, V> map) {
		this.map = map;
	}
	
	// For debug only.
	public K[] getKeys() {
		return keys;
	}
	
	public V[] getValues() {
		return values;
	}
}
