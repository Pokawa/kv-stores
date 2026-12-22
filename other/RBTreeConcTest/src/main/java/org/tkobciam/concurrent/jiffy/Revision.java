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
import java.util.List;

import org.tkobciam.concurrent.MultiversionNavigableMapException;
import org.tkobciam.concurrent.jiffy.SingleMultiVal.MultiValIndices;

// Is public to enable debug in ConcTest. Should be nothing

public class Revision<K, V> {
	final static int REGULAR = 0;
	final static int SPLIT = 1;
	final static int MERGE = 2;
	final static int MERGE_TERMINATOR = 4;

	protected MultiVal<K, V> value;
	BatchDescriptor<K, V> descriptor = null;
	int indexOfLeftmostRelevantBatchKey = -1;
	int indexOfRightmostRelevantBatchKey = -1;
	MultiValIndices<K> nextIndices;
	long version = -1;
	Revision<K, V> next;

	double autoscaleParamForReads = 0;
	double autoscaleParamForUpdates = 0;

	public boolean bulk = false;
	public List<Revision<K, V>> bulkRevs;

	protected int type;

	Revision(MultiVal<K, V> value, long version, Revision<K, V> next) {
		this.value = value;
		this.version = version;
		this.next = next;
	}

	Revision(MultiVal<K, V> value, long version, BatchDescriptor<K, V> descriptor, K nodeLeftKey,
			int indexOfLeftmostRelevantBatchKey, int indexOfRightmostRelevantBatchKey, K rightmostRelevantBatchKey,
			Revision<K, V> next, MultiValIndices<K> nextIndices) {
		this.type = REGULAR;

		this.value = value;
		this.version = version;
		this.descriptor = descriptor;
		this.indexOfLeftmostRelevantBatchKey = indexOfLeftmostRelevantBatchKey;
		this.indexOfRightmostRelevantBatchKey = indexOfRightmostRelevantBatchKey;
		this.next = next;
		this.nextIndices = nextIndices;
	}

	public int getType() {
		return type;
	}

	public MultiVal<K, V> getValue() {
		return value;
	}

	public void setValue(MultiVal<K, V> value, MultiValIndices<K> nextIndices) {
		if (this.value != null)
			throw new MultiversionNavigableMapException("The value field is already set.");
		this.value = value;
		this.nextIndices = nextIndices;
	}

	public int size() {
		if (value == null)
			throw new MultiversionNavigableMapException("Should not happen.");
		return value.size();
	}

	protected Revision<K, V> acquireNext() {
		return (Revision<K, V>) NEXT.getAcquire(this);
	}

	protected void nullNext() {
		NEXT.setOpaque(this, null);
	}

	protected void setVersion(long version) {
		VERSION.setOpaque(this, version);
	}

	protected long acquireVersion() {
		return (long) VERSION.getOpaque(this);
	}

	public long effectiveVersion() {
		long version = acquireVersion();
		if (version > 0 || type == MERGE_TERMINATOR || descriptor == null)
			return version;

		version = descriptor.acquireVersion();
		if (version > 0)
			setVersion(version);
		return version;
	}

	protected long trySetVersion(long version) {
		long oldVersion = acquireVersion();
		if (oldVersion > 0)
			return oldVersion;

		long witness = (long) VERSION.compareAndExchange(this, oldVersion, version);
		if (witness == oldVersion)
			return version;
		return witness;
	}

	protected long getVersion() {
		return (long) VERSION.getOpaque(this);
	}

	protected double[] getAutoscaleParam() {
		return new double[] { (double) AUTOSCALE_PARAM_FOR_READS.getOpaque(this),
				(double) AUTOSCALE_PARAM_FOR_UPDATES.getOpaque(this) };
	}

	protected void setAutoscaleParam(double[] param) {
		AUTOSCALE_PARAM_FOR_READS.setOpaque(this, param[0]);
		AUTOSCALE_PARAM_FOR_UPDATES.setOpaque(this, param[1]);
	}

	@Override
	public String toString() {
		if (value == null && version == 0)
			return "TRev";

		// DEBUG
		K nodeLeftKey = null;
		StringBuilder builder = new StringBuilder();
		builder.append(String.format("(%s) Rev%s, ver: %d, desc: %s, leftKey: %s (lBi: %d rBi: %d), val: %s%s", myId(),
				(bulk ? " bulk " + bulk + " " : ""), version,
				(descriptor == null ? "null" : descriptor.acquireVersion()), nodeLeftKey,
				indexOfLeftmostRelevantBatchKey, indexOfRightmostRelevantBatchKey, getValue(),
				(bulk ? ", #bulkrevs: " + bulkRevs + "#" : "")));
		return builder.toString();
	}

	protected String myId() {
		return super.toString();
	}

	// VarHandle mechanics
	private static final VarHandle NEXT;
	private static final VarHandle VERSION;
	private static final VarHandle AUTOSCALE_PARAM_FOR_READS;
	private static final VarHandle AUTOSCALE_PARAM_FOR_UPDATES;

	static {
		try {
			MethodHandles.Lookup l = MethodHandles.lookup();
			NEXT = l.findVarHandle(Revision.class, "next", Revision.class);
			VERSION = l.findVarHandle(Revision.class, "version", long.class);
			AUTOSCALE_PARAM_FOR_READS = l.findVarHandle(Revision.class, "autoscaleParamForReads", double.class);
			AUTOSCALE_PARAM_FOR_UPDATES = l.findVarHandle(Revision.class, "autoscaleParamForUpdates", double.class);

		} catch (ReflectiveOperationException e) {
			throw new ExceptionInInitializerError(e);
		}
	}

	public String listVersion() {
		StringBuilder builder = new StringBuilder();
		builder.append("[ " + version + ", ");
		int i = 0;
		
		while (i < 10) {
			var r = acquireNext();
			if (r == null)
				break;
			builder.append(r.version + ", ");
			i++;
		}
		
		builder.append(" ]");
		return builder.toString();
	}
}