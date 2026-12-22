package org.tkobciam.concurrent.conctest;

public class CheckerInternalException extends RuntimeException {
	private static final long serialVersionUID = 5452108310136552664L;

	public CheckerInternalException() {
		super();
	}

	public CheckerInternalException(String message, Throwable cause, boolean enableSuppression,
			boolean writableStackTrace) {
		super(message, cause, enableSuppression, writableStackTrace);
	}

	public CheckerInternalException(String message, Throwable cause) {
		super(message, cause);
	}

	public CheckerInternalException(String message) {
		super(message);
	}

	public CheckerInternalException(Throwable cause) {
		super(cause);
	}
}
