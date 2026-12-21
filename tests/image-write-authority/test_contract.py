#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 Wilwous
"""Original symbolic observation examples; no PPC execution or runtime model."""
import unittest

def store(state,offset,payload):
 return state[:offset]+tuple(payload)+state[offset+len(payload):]

class ObservationBoundary(unittest.TestCase):
 def setUp(self):
  self.a=tuple('a'+str(i) for i in range(8));self.b=tuple('b'+str(i) for i in range(8))
  self.left=(17,34,51,68);self.right=(85,102,119,136)
 def test_complete_overwrite_hides_initial_symbols_after_both_stores(self):
  # Algebraic substitution removes every initial symbol, without sampling values.
  for initial in [self.a,self.b]:
   result=store(store(initial,0,self.left),4,self.right)
   self.assertEqual(result,self.left+self.right)
 def test_early_or_intermediate_observer_distinguishes_initial_state(self):
  self.assertNotEqual(self.a,self.b)
  self.assertNotEqual(store(self.a,0,self.left),store(self.b,0,self.left))
 def test_alias_after_overwrite_changes_guest_visible_effect(self):
  final=self.left+self.right
  self.assertNotEqual(store(final,7,('alias',)),final)
 def test_missing_last_byte_does_not_establish_initialization_independence(self):
  self.assertNotEqual(store(store(self.a,0,self.left),4,self.right[:3]),store(store(self.b,0,self.left),4,self.right[:3]))
 def test_byte_projection_at_each_cut(self):
  # Two distinct symbolic initial states. Bit i selects observed byte i.
  cuts=[(self.a,self.b)]
  for offset,payload in [(0,self.left),(4,self.right)]:
   cuts.append(tuple(store(v,offset,payload) for v in cuts[-1]))
  counts=[]
  for (x,y),live in zip(cuts,(255,240,0)):
   differences=sum((a!=b)<<i for i,(a,b) in enumerate(zip(x,y)))
   self.assertEqual(differences,live)
   counts.append(sum(not(mask&differences) for mask in range(256)))
  self.assertEqual(counts,[1,16,256])
  self.assertEqual(counts[0]*counts[1]*counts[2],4096)
 def test_aligned_stack_intersection_by_residue(self):
  # Normalized offsets only. No title address or payload.
  spans=[(-40,8),(-32,8),(-24,8),(-16,8),(-8,4),(-496,4)]
  self.assertEqual(sum(n for _,n in spans),40)
  for residue in range(0,16,4):
   word=0x10000+residue
   candidates={p for d,n in spans for p in range(word-d-n+1,word+4-d) if p%16==0}
   oracle={word+i-d-j for d,n in spans for i in range(4) for j in range(n)
           if (word+i-d-j)%16==0}
   self.assertEqual(candidates,oracle)
   self.assertTrue(candidates)
if __name__=='__main__':unittest.main()
