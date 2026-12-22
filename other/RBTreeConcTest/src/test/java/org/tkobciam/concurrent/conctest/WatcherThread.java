package org.tkobciam.concurrent.conctest;

import org.tkobciam.concurrent.jiffy.Jiffy;

public class WatcherThread extends Thread {

	private volatile boolean quit = false;
	Jiffy<Integer, String> map;
	
	public WatcherThread(Jiffy<Integer, String> map) {
		this.map = map;
	}
	
	@Override
	public void run() {
		while (!quit) {
			try {
				Thread.sleep(1000);
			} catch (InterruptedException e) {
				e.printStackTrace();
			}
			
			System.out.println("===\n" + map.debugAll() + "---");
		}
	}
	
	public void quit() {
		quit = true;
	}
}
