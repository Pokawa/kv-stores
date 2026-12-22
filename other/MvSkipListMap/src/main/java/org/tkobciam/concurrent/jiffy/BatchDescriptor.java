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

class BatchDescriptor<K, V> {

	Batch<K, V> batch;
	private long version = 0;
	private boolean finished = false;

	protected BatchDescriptor(Batch<K, V> batch, long optimisticVersion) {
		this.batch = batch;
		this.version = -optimisticVersion;
	}

	protected long acquireVersion() {
		return (long) VERSION.getOpaque(this);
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

	protected boolean isFinished() {
		return (boolean) FINISHED.getOpaque(this);
	}

	protected void finish() {
		FINISHED.setOpaque(this, true);
	}
	
	public String toString() {
		return String.format("[Descriptor, ver: %d, finished: %s]", version, finished);
	}

	// VarHandle mechanics
	private static final VarHandle FINISHED;
	private static final VarHandle VERSION;

	static {
		try {
			MethodHandles.Lookup l = MethodHandles.lookup();
			FINISHED = l.findVarHandle(BatchDescriptor.class, "finished", boolean.class);
			VERSION = l.findVarHandle(BatchDescriptor.class, "version", long.class);
		} catch (ReflectiveOperationException e) {
			throw new ExceptionInInitializerError(e);
		}
	}
}
