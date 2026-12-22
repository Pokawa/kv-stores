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

import java.lang.invoke.MethodHandles;
import java.lang.invoke.VarHandle;

import org.tkobciam.concurrent.jiffy.SingleMultiVal.MultiValIndices;

public class MergeRevision<K, V> extends Revision<K, V> {

	Revision<K, V> rightNext;
	Node<K, V> nodeToTerminate;
	K keyOfRightNode;
	MergeTerminatorRevision<K, V> mergeTerminator;
	boolean readyToGC = false;

	public MergeRevision(MultiVal<K, V> value, long version, Revision<K, V> leftNext, Revision<K, V> rightNext, Node<K, V> nodeToTerminate,
			MergeTerminatorRevision<K, V> mergeTerminator) {
		super(value, version, leftNext);
		this.type = MERGE;
		assert version <= 0;
		this.rightNext = rightNext;
		this.nodeToTerminate = nodeToTerminate;
		this.keyOfRightNode = nodeToTerminate.key;
		this.mergeTerminator = mergeTerminator;
	}
	
	public MergeRevision(MultiVal<K, V> value, long version, BatchDescriptor<K, V> descriptor, K nodeLeftKey, 
			int indexOfLeftmostRelevantBatchKey,
			int indexOfRightmostRelevantBatchKey,
			K rightmostRelevantBatchKey,
			Revision<K, V> leftNext, MultiValIndices<K> leftIndices, Revision<K, V> rightNext, Node<K, V> nodeToTerminate,
			MergeTerminatorRevision<K, V> mergeTerminator) {
		super(value, version, descriptor, nodeLeftKey, 
				indexOfLeftmostRelevantBatchKey,
				indexOfRightmostRelevantBatchKey,
				rightmostRelevantBatchKey, leftNext, leftIndices);
		this.type = MERGE;
		assert version <= 0;
		this.rightNext = rightNext;
		this.nodeToTerminate = nodeToTerminate;
		this.keyOfRightNode = nodeToTerminate.key;
		this.mergeTerminator = mergeTerminator;
	}

	protected Revision<K, V> acquireRightNext() {
		return (Revision<K, V>) RIGHT_NEXT.getAcquire(this);
	}

	protected void nullRightNext() {
		RIGHT_NEXT.setOpaque(this, null);
	}
	
	protected boolean acquireReadyToGC() {
		return (boolean) READY_TO_GC.getAcquire(this);
	}
	
	protected void setReadyToGC() {
		READY_TO_GC.setOpaque(this, true);
	}

	@Override
	public String toString() {
		// debug
		K nodeLeftKey = null;
		return String.format("(%s) MRev ver: %d, desc: %s, leftKey: %s (lBi: %d rBi: %d), rtGC: %s, val: %s", myId(), version, (descriptor == null ? "null" : descriptor.acquireVersion()), nodeLeftKey, indexOfLeftmostRelevantBatchKey, indexOfRightmostRelevantBatchKey, acquireReadyToGC(), getValue());
	}

	// VarHandle mechanics
	private static final VarHandle RIGHT_NEXT;
	private static final VarHandle READY_TO_GC;

	static {
		try {
			MethodHandles.Lookup l = MethodHandles.lookup();
			RIGHT_NEXT = l.findVarHandle(MergeRevision.class, "rightNext", Revision.class);
			READY_TO_GC = l.findVarHandle(MergeRevision.class, "readyToGC", boolean.class);
		} catch (ReflectiveOperationException e) {
			throw new ExceptionInInitializerError(e);
		}
	}


}
