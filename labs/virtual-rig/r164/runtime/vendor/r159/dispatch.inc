  case Op::mov:
  case Op::lit:
    r[a] = word(b);
    break;
  case Op::add:
    put(a, add(val(a), val(b)));
    break;
  case Op::sub:
    put(a, sub(val(a), val(b)));
    break;
  case Op::mul:
    put(a, scale(val(a), val(b)));
    break;
  case Op::abs:
    put(a, val(a) < 0 ? sub(0, val(a)) : val(a));
    break;
  case Op::clip:
    put(a, clip(val(a)));
    break;
  case Op::iadd:
    r[a] = uint32_t(r[a] + word(b));
    break;
  case Op::isub:
    r[a] = uint32_t(r[a] - word(b));
    break;
  case Op::shl:
    r[a] = uint32_t(r[a]) << (word(b) & 31);
    break;
  case Op::shr:
    r[a] = uint32_t(r[a]) >> (word(b) & 31);
    break;
  case Op::band:
    r[a] = uint32_t(r[a] & word(b));
    break;
  case Op::sample:
    put(a, sine(Phase(r[b])));
    break;
  case Op::adv:
    r[a] = advance(Phase(r[a]), Phase(word(b)));
    break;
  case Op::next: {
    auto phase = Phase(r[b]);
    auto step = Phase(word(c));
    put(a, sine(phase));
    r[b] = advance(phase, step);
    break;
  }
  case Op::noise: {
    uint32_t z = r[b];
    if (!z)
      z = 1;
    z ^= z << 13;
    z ^= z >> 17;
    z ^= z << 5;
    r[b] = z;
#if DSP_FIXED
    put(a, fromWord(z));
#else
    put(a, Sample(z) / 2147483648. - 1.);
#endif
    break;
  }
