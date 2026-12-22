package org.tkobciam.concurrent.conctest;

public class CheckerException extends Exception {
	private static final long serialVersionUID = 3590258725929813793L;

	public CheckerException() {
		super();
	}

	public CheckerException(String message, Throwable cause, boolean enableSuppression, boolean writableStackTrace) {
		super(message, cause, enableSuppression, writableStackTrace);
	}

	public CheckerException(String message, Throwable cause) {
		super(message, cause);
	}

	public CheckerException(String message) {
		super(message);
	}

	public CheckerException(Throwable cause) {
		super(cause);
	}	
}
