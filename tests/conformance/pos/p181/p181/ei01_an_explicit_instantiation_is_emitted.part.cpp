// The unit that defines what ei01_an_explicit_instantiation_is_emitted.cpp uses: Box<double>'s members through an
// explicit instantiation definition of the class, and scale<float> through one of the function. Nothing here
// calls them.
template <typename T> struct Box {
    T v;
    T twice() const;
    T thrice() const { return v + v + v; }
    static T zero();
};
template <typename T> T Box<T>::twice() const { return v + v; }
template <typename T> T Box<T>::zero() { return T(); }
template struct Box<double>;

template <typename T> T scale(T x, int k) { return x * k; }
template float scale<float>(float, int);

int partReady() { return 1; }
