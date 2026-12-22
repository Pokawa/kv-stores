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

public class MergeTerminatorRevision<K, V> extends Revision<K, V> {

	Node<K, V> node;
	Node<K, V> mergedIntoNode = null;
	MergeRevision<K, V> mergeRevision = null;
	int indexOfKeyInNextMultiVal; // key to be removed
	int endSizeWithIndices; // used in batches only

	public MergeTerminatorRevision(long version, Node<K, V> node, Revision<K, V> next,
			int indexOfKeyInNextMultiVal) {
		super(null, version, null, null, -1, -1, null, next, null);
		this.type = MERGE_TERMINATOR;
		this.node = node;
		this.indexOfKeyInNextMultiVal = indexOfKeyInNextMultiVal;
	}

	public MergeTerminatorRevision(long version, BatchDescriptor<K, V> descriptor, K nodeLeftKey,
			int indexOfLeftmostRelevantBatchKey,
			int indexOfRightmostRelevantBatchKey,
			K rightmostRelevantBatchKey, Node<K, V> node, Revision<K, V> next, 
			MultiValIndices<K> indices) {
		super(null, version, descriptor, nodeLeftKey, 
				indexOfLeftmostRelevantBatchKey,
				indexOfRightmostRelevantBatchKey,
				rightmostRelevantBatchKey, next, indices);
		this.type = MERGE_TERMINATOR;
		this.node = node;
		this.endSizeWithIndices = indices.endSize;
		// this.indices = indices;
	}

	protected void setMergeRevision(MergeRevision<K, V> mergeRevision) {
		MERGE_REVISION.setOpaque(this, mergeRevision);
	}

	protected MergeRevision<K, V> acquireMergeRevision() {
		return (MergeRevision<K, V>) MERGE_REVISION.getOpaque(this);
	}

	protected void setMergedIntoNode(Node<K, V> mergedIntoNode) {
		MERGED_INTO_NODE.setRelease(this, mergedIntoNode);
	}

	protected Node<K, V> acquireMergedIntoNode() {
		return (Node<K, V>) MERGED_INTO_NODE.getAcquire(this);
	}

	@Override
	public String toString() {
		K nodeLeftKey = null;
		return String.format("(%s) MTRev, desc: %s, leftKey %s (lBi: %d rBi: %d), idx: %d, next: %s, mergeRev: %s, mergedIntoNode: %s",
				myId(), (descriptor == null ? "null" : descriptor.acquireVersion()), nodeLeftKey, indexOfLeftmostRelevantBatchKey, indexOfRightmostRelevantBatchKey, indexOfKeyInNextMultiVal,
				next, mergeRevision, mergedIntoNode);
	}

	// VarHandle mechanics
	private static final VarHandle MERGE_REVISION;
	private static final VarHandle MERGED_INTO_NODE;

	static {
		try {
			MethodHandles.Lookup l = MethodHandles.lookup();
			MERGE_REVISION = l.findVarHandle(MergeTerminatorRevision.class, "mergeRevision",
					MergeRevision.class);
			MERGED_INTO_NODE = l.findVarHandle(MergeTerminatorRevision.class, "mergedIntoNode", Node.class);
		} catch (ReflectiveOperationException e) {
			throw new ExceptionInInitializerError(e);
		}
	}
}
