//- -----------------------------------------------------------------------------------------------------------------------
// 2020-01-19 papa Creative Commons - http://creativecommons.org/licenses/by-nc-sa/3.0/de/
//- -----------------------------------------------------------------------------------------------------------------------


#ifndef RINGBUFFER_H_
#define RINGBUFFER_H_

#include <new>

template<class TYPE,int SIZE>
class RingStack {
  TYPE* _buffer = nullptr;
  TYPE* _current;
  int   _count;
  uint32_t _total = 0;

  TYPE& first () {
    return _buffer[0];
  }

  TYPE& last () {
    return _buffer[SIZE-1];
  }

public:
  RingStack () {
    _current = nullptr;
    _count = 0;
  }

  // Call at the start of setup(), before any other access. The tables are too big for the static RAM of core 4, and
  // memory taken in a constructor (before the scheduler runs) is missing for the system tasks: no boot at all.
  bool begin () {
    if( _buffer == nullptr ) _buffer = new (std::nothrow) TYPE[SIZE](); // (): zeroed
    if( _buffer == nullptr ) return false;
    _current = &first();
    return true;
  }

  int size () const { return SIZE; }

  int count () const { return _count; }

  // number of entries ever added
  uint32_t total () const { return _total; }

  bool shift () {
    if( _count < SIZE ) _count++;
    _total++;
    _current--;
    if( _current < _buffer ) _current = &last();
    return _count == SIZE;
  }

  bool shift (const TYPE& data) {
    bool result = shift();
    *_current = data;
    return result;
  }

  TYPE& pop () {
    if(_count) {
      _count--;
      return *(_buffer + ((_current - _buffer + _count) % SIZE));
    }
    return *_current;
  }

  TYPE& operator [] (int index) {
    index = std::min(index,_count-1);
    return *(_buffer + ((_current - _buffer + index) % SIZE));
  }

  const TYPE& operator [] (int index) const {
    index = std::min(index,_count-1);
    return *(_buffer + ((_current - _buffer + index) % SIZE));
  }
};


#endif /* RINGBUFFER_H_ */
