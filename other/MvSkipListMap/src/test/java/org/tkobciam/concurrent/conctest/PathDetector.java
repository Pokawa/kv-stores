package org.tkobciam.concurrent.conctest;

import java.util.HashMap;
import java.util.HashSet;
import java.util.Iterator;
import java.util.Map;
import java.util.Set;
import java.util.Stack;

import org.jgrapht.Graph;

public class PathDetector {

	public static class CycleFoundException extends CheckerException {
		private static final long serialVersionUID = -7178999731297836442L;
		Stack<Node> stack;

		public CycleFoundException(Stack<Node> stack) {
			this.stack = stack;
		}

		public String getCycle() {
			StringBuilder builder = new StringBuilder();
			builder.append("cycle: \n");
			Iterator<Node> iter = stack.iterator();
			while (iter.hasNext()) {
				builder.append(iter.next() + "\n");
			}
			return builder.toString();
		}
	}

	enum Color {
		Gray, Black;
	}

	Graph<Node, LabeledEdge> graph;
	Node source;
	Map<Node, Color> nodesColors;
	Stack<Node> stack;
	Set<Node> reachableNodes;
	

	public PathDetector(Graph<Node, LabeledEdge> graph, Node source) {
		this.graph = graph;
		this.source = source;
		this.reachableNodes = new HashSet<>();
		reset();
	}

	public void reset() {
		this.nodesColors = new HashMap<>();
		this.stack = new Stack<>();
	}

	public boolean pathExistsTo(Node target) throws CycleFoundException {
		if (source.maxTimestamp <= target.minTimestamp)
			return true;
		
		if (reachableNodes.contains(target))
			return true;
		
		reset();
		stack.push(source);

		while (!stack.isEmpty()) {
			Node currentNode = stack.peek();
			Color currentColor = nodesColors.get(currentNode);
			if (currentColor == null) {
				nodesColors.put(currentNode, Color.Gray);
				reachableNodes.add(currentNode);
				Set<LabeledEdge> outgoingEdges = graph.outgoingEdgesOf(currentNode);
				for (LabeledEdge e : outgoingEdges) {
					Node neighbour = graph.getEdgeTarget(e);
					reachableNodes.add(neighbour);
					if (neighbour.equals(target)) 
						return true;
					Color neighbourColor = nodesColors.get(neighbour);
					if (Color.Gray.equals(neighbourColor))
						throw new CycleFoundException(stack);
					if (neighbourColor == null && !(target.maxTimestamp <= neighbour.minTimestamp))
						stack.push(neighbour);
				}
			} else {
				nodesColors.put(currentNode, Color.Black);
				stack.pop();
			}
		}

		return false;
	}
}
