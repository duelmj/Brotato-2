"""How the machines of the other maps are made: a model of their own, or one from the Scrapyard in new materials with parts added."""
from kit import *
from models import MODELS


def maker(prefix, swap):
    """Returns two decorators. new(...) registers a model under the prefix. again(name) first builds the original with the materials in swap replaced (a colour works too, for
    materials without a name)."""
    def new(ground=True, ao=0.75):
        def wrap(fn):
            MODELS[prefix + fn.__name__] = (fn, ground, ao)
            return fn
        return wrap

    def again(more=None, keep=()):
        def wrap(extra):
            fn, ground, ao = MODELS[extra.__name__]
            look = {a if isinstance(a, tuple) else id(a): b for a, b in {**swap, **(more or {})}.items() if a not in keep}

            def build(m):
                fn(m)
                m.mats = [look.get(id(x)) or look.get(tuple(x.rgb)) or x for x in m.mats]
                extra(m)
            MODELS[prefix + extra.__name__] = (build, ground, ao)
            return extra
        return wrap
    return new, again
