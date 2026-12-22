package org.tkobciam.concurrent.conctest;

import org.jgrapht.graph.DefaultEdge;

public class LabeledEdge extends DefaultEdge {

	public enum LabelType {
		ProgramOrder("PO"), Timestamp("TS"), Witness("WT"), Overwritten("OW"), InitTimestampRefinment("ITSR"),
		TimestampRefinement("TSR"), FollowRefinement("FR"), FollowDeleteRefinement("FDR"), DeleteRefinement("DR");

		String s;

		LabelType(String s) {
			this.s = s;
		}

		public String toString() {
			return s;
		}
	}

	private static final long serialVersionUID = 2721712436167625647L;
	LabelType label;

	public LabeledEdge(LabelType label) {
		super();
		this.label = label;
	}

	public LabelType getLabel() {
		return label;
	}

	public String toStringShort() {
		return String.format("(%s)", label);
	}
	
	@Override
	public String toString() {
		return String.format("(%s : %s : %s)", getSource(), getTarget(), label);
	}
}
