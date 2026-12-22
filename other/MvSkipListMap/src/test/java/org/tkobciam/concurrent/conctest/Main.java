package org.tkobciam.concurrent.conctest;

import org.apache.commons.cli.CommandLine;
import org.apache.commons.cli.CommandLineParser;
import org.apache.commons.cli.DefaultParser;
import org.apache.commons.cli.HelpFormatter;
import org.apache.commons.cli.Options;
import org.apache.commons.cli.ParseException;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.tkobciam.concurrent.jiffy.Jiffy;

import java.util.Arrays;
import java.util.List;
import java.util.stream.Collectors;

public class Main {
	private static final Logger log = LoggerFactory.getLogger(Main.class);

	public static void main(String[] args) {
		CommandLineParser parser = new DefaultParser();

		Options options = new Options();
		options.addOption("m", "mode", true,
				"test mode {0,1,2}: 0 (default, short, not even cycle detection), 1 (short), 2 (full)");
		options.addOption("s", "statistics", false, "output detailed statistics");
		options.addOption("t", "threads", true, "number of worker threads");
		
		options.addOption("e", "exectime", true, "exec time (milliseconds)");
		options.addOption("w", "warmuptime", true, "warmup time (milliseconds)");

		options.addOption("h", "help", false, "print this message");
		
		int mode = 0;
		int threads = 16;
		boolean statistics = false;

		int exectime = 500;
		int warmuptime = 5000;
		
		try {
			CommandLine line = parser.parse(options, args);

			if (line.hasOption("mode")) {
				mode = Integer.parseInt(line.getOptionValue("mode"));
				if (mode < 0 || mode > 2)
					throw new ParseException("Mode should be in 0, 1, or 2");
			}
			
			if (line.hasOption("statistics")) {
				statistics = true;
			}
	
			if (line.hasOption("threads")) {
				threads = Integer.parseInt(line.getOptionValue("threads"));
				if (threads <= 0)
					throw new ParseException("Number of threads should be greater than 0");
			}
			
			if (line.hasOption("exectime")) {
				exectime = Integer.parseInt(line.getOptionValue("exectime"));
				if (exectime < 0)
					throw new ParseException("Exec time has to be greater or equal 0");
			}
			
			if (line.hasOption("warmuptime")) {
				warmuptime = Integer.parseInt(line.getOptionValue("warmuptime"));
				if (warmuptime < 0)
					throw new ParseException("Warmup time has to be greater or equal 0");
			}
			
			if (line.hasOption("help")) {
				HelpFormatter formatter = new HelpFormatter();
				formatter.printHelp("conctest", options);
				System.exit(0);
			}
		} catch (ParseException exp) {
			System.out.println("Unexpected exception: " + exp.getMessage());
			System.exit(1);
		}

		log.info("Running Concurrent Test: mode: {}, threads: {}, statistics: {}", mode, threads, statistics);
		
		/* skipvector concurrent tests */
		ConcurrentTestParser concurrentTestParser = new ConcurrentTestParser();
		List<Trace> traces = concurrentTestParser.parse();
		TraceChecker checker = new TraceChecker(traces);
		checker.run(TraceChecker.Mode.getMode(mode));

		System.out.println("Finished.");
		/* skipvector concurrent tests */
	}
}
