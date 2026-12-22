package org.tkobciam.utils;

// https://stackoverflow.com/questions/457629/how-to-return-multiple-objects-from-a-java-method
public class Quad<F, S, T, L> {

	public static <P, Q, R, S> Quad<P, Q, R, S> makeTriple(P p, Q q, R r, S s) {
		return new Quad<P, Q, R, S>(p, q, r, s);
	}

	public final F first;
	public final S second;
	public final T third;
	public final L fourth;

	public Quad(F first, S second, T third, L fourth) {
		this.first = first;
		this.second = second;
		this.third = third;
		this.fourth = fourth;
	}

	@Override
	public int hashCode() {
		final int prime = 31;
		int result = 1;
		result = prime * result + ((first == null) ? 0 : first.hashCode());
		result = prime * result + ((second == null) ? 0 : second.hashCode());
		result = prime * result + ((third == null) ? 0 : third.hashCode());
		result = prime * result + ((fourth == null) ? 0 : fourth.hashCode());
		return result;
	}

	@Override
	public boolean equals(Object obj) {
		if (this == obj) {
			return true;
		}
		if (obj == null) {
			return false;
		}
		if (getClass() != obj.getClass()) {
			return false;
		}
		@SuppressWarnings("rawtypes")
		Quad other = (Quad) obj;
		if (first == null) {
			if (other.first != null) {
				return false;
			}
		} else if (!first.equals(other.first)) {
			return false;
		}
		if (second == null) {
			if (other.second != null) {
				return false;
			}
		} else if (!second.equals(other.second)) {
			return false;
		}
		if (third == null) {
			if (other.third != null) {
				return false;
			}
		} else if (!third.equals(other.third)) {
			return false;
		}
		if (fourth == null) {
			if (other.fourth != null) {
				return false;
			}
		} else if (!fourth.equals(other.fourth)) {
			return false;
		}
		return true;
	}

	public boolean isInstance(Class<?> classA, Class<?> classB, Class<?> classC, Class<?> classD) {
		return classA.isInstance(first) && classB.isInstance(second) && classC.isInstance(third)
				&& classD.isInstance(fourth);
	}

	@SuppressWarnings("unchecked")
	public static <P, Q, R, S> Quad<P, Q, R, S> cast(Quad<?, ?, ?, ?> quad, Class<P> pClass, Class<Q> qClass,
			Class<R> rClass, Class<S> sClass) {

		if (quad.isInstance(pClass, qClass, rClass, sClass)) {
			return (Quad<P, Q, R, S>) quad;
		}

		throw new ClassCastException();

	}

}