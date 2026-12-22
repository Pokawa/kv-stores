package org.tkobciam.utils;

// https://stackoverflow.com/questions/457629/how-to-return-multiple-objects-from-a-java-method
public class Triple<F, S, T> {

    public static <P, Q, R> Triple<P, Q, R> makeTriple(P p, Q q, R r) {
        return new Triple<P, Q, R>(p, q, r);
    }

    public final F first;
    public final S second;
    public final T third;

    public Triple(F first, S second, T third) {
        this.first = first;
        this.second = second;
        this.third = third;
    }

    @Override
    public int hashCode() {
        final int prime = 31;
        int result = 1;
        result = prime * result + ((first == null) ? 0 : first.hashCode());
        result = prime * result + ((second == null) ? 0 : second.hashCode());
        result = prime * result + ((third == null) ? 0 : third.hashCode());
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
        Triple other = (Triple) obj;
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
        return true;
    }

    public boolean isInstance(Class<?> classA, Class<?> classB, Class<?> classC) {
        return classA.isInstance(first) && classB.isInstance(second) && classC.isInstance(third);
    }

    @SuppressWarnings("unchecked")
    public static <P, Q, R> Triple<P, Q, R> cast(Triple<?, ?, ?> triple, Class<P> pClass, Class<Q> qClass, Class<R> rClass) {

        if (triple.isInstance(pClass, qClass, rClass)) {
            return (Triple<P, Q, R>) triple;
        }

        throw new ClassCastException();

    }

}