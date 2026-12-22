package org.tkobciam.concurrent.conctest;

import java.io.File;
import java.io.FileNotFoundException;
import java.util.ArrayList;
import java.util.List;
import java.util.Scanner;

public class ConcurrentTestParser {
  private static final String fileName = "trace.txt";
  private Scanner scanner;

  public List<Trace> parse() {
    List<Trace> traces = new ArrayList<>();

    try {
      File file = new File(fileName);
      scanner = new Scanner(file);
      scanner.useDelimiter("\\s+");
      int threadNum = scanner.nextInt();

      for (int thread = 0; thread < threadNum; thread++) {
        int threadId = scanner.nextInt();
        int seq = scanner.nextInt();
        int eventsSize = scanner.nextInt();

        Trace trace = new Trace(threadId);

        for (int event = 0; event < eventsSize; event++) {
          String eventType = scanner.next();
          trace.append(toEvent(eventType));
        }

        traces.add(trace);
      }
    } catch (FileNotFoundException e) {
      System.out.println("File not found!");
      e.printStackTrace();
    } catch (Exception e) {
      System.out.println("Error occurred!");
      e.printStackTrace();
    }

    return traces;
  }

  private Trace.Event toEvent(String eventType) {
    switch (eventType) {
    case "Get":
      return toGetEvent();
    case "Put":
      return toPutEvent();
    case "Del":
      return toDeleteEvent();
    case "Snp":
      return toSnapshotEvent();
    case "Ts":
      return toTimestampEvent();
    default:
      throw new RuntimeException("Unsupported event");
    }
  }

  private Trace.GetEvent toGetEvent() {
    int threadId = scanner.nextInt();
    int seq = scanner.nextInt();
    int key = scanner.nextInt();
    String value = nextOptional();

    return new Trace.GetEvent(key, value);
  }

  private Trace.PutEvent toPutEvent() {
    int threadId = scanner.nextInt();
    int seq = scanner.nextInt();
    int key = scanner.nextInt();
    String value = nextOptional();
    String oldValue = nextOptional();

    return new Trace.PutEvent(key, value, oldValue);
  }

  private Trace.DeleteEvent toDeleteEvent() {
    int threadId = scanner.nextInt();
    int seq = scanner.nextInt();
    int key = scanner.nextInt();
    String oldValue = nextOptional();

    return new Trace.DeleteEvent(key, oldValue);
  }

  private Trace.SnapshotEvent toSnapshotEvent() {
    int threadId = scanner.nextInt();
    int seq = scanner.nextInt();
    int getEventsSize = scanner.nextInt();
    Trace.SnapshotEvent snapshotEvent = new Trace.SnapshotEvent();

    for (int getEvent = 0; getEvent < getEventsSize; getEvent++) {
      String getType = scanner.next();
      int getEventThreadId = scanner.nextInt();
      int getEventSeq = scanner.nextInt();
      int key = scanner.nextInt();
      String value = nextOptional();

      snapshotEvent.append(key, value);
    }

    return snapshotEvent;
  }

  private Trace.TimestampEvent toTimestampEvent() {
    int threadId = scanner.nextInt();
    int seq = scanner.nextInt();
    long timestamp = scanner.nextLong();

    return new Trace.TimestampEvent(timestamp);
  }

  private String nextOptional() {
    String next = scanner.next();
    return "nullptr".equals(next) ? null : next;
  }
}
