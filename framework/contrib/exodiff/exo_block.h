// Copyright(C) 2008-2017 National Technology & Engineering Solutions
// of Sandia, LLC (NTESS).  Under the terms of Contract DE-NA0003525 with
// NTESS, the U.S. Government retains certain rights in this software.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are
// met:
//
//     * Redistributions of source code must retain the above copyright
//       notice, this list of conditions and the following disclaimer.
//
//     * Redistributions in binary form must reproduce the above
//       copyright notice, this list of conditions and the following
//       disclaimer in the documentation and/or other materials provided
//       with the distribution.
//
//     * Neither the name of NTESS nor the names of its
//       contributors may be used to endorse or promote products derived
//       from this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
//

#ifndef EXO_BLOCK_H
#define EXO_BLOCK_H

#include "exo_entity.h"
#include <iostream>

#include <string>
#include <vector>

template <typename INT>
class ExoII_Read;

template <typename INT>
class Exo_Block : public Exo_Entity
{
public:
  Exo_Block();
  Exo_Block(int file_id, size_t exo_block_id);
  Exo_Block(int file_id, size_t id, const char * type, size_t num_e, size_t num_npe);
  ~Exo_Block() override;

  std::string Load_Connectivity();
  std::string Free_Connectivity();

  // Access functions:

  const std::string & Elmt_Type() const { return elmt_type; }

  /**
   * For a regular block, the number of nodes in each of its elements. For an "NSIDED" (polygon)
   * block, Exodus instead reports the total node count summed over the whole block, since the
   * elements have differing node counts; use Num_Nodes_per_Elmt(elmt_index) for those. For an
   * "NFACED" (polyhedron) block it is zero, since such a block stores faces rather than nodes.
   */
  size_t Num_Nodes_per_Elmt() const { return num_nodes_per_elmt; }

  //! The number of nodes in element \p elmt_index, valid for polygon and regular blocks alike
  size_t Num_Nodes_per_Elmt(size_t elmt_index) const;

  //! Whether this is an "NFACED" block, whose elements are polyhedra defined by their faces
  bool Is_Nfaced() const { return is_nfaced; }

  /**
   * The number of faces summed over the whole block, which is what Exodus reports for an "NFACED"
   * block, since its elements have differing face counts. Zero for every other block type, none of
   * which stores face connectivity.
   */
  size_t Total_Faces() const { return total_faces; }

  //! The number of faces of element \p elmt_index of this "NFACED" block
  size_t Num_Faces_per_Elmt(size_t elmt_index) const;

  //! The number of nodes of local face \p face_index of element \p elmt_index
  size_t Num_Nodes_per_Face(size_t elmt_index, size_t face_index) const;

  //! The 1-offset node ids of local face \p face_index of element \p elmt_index
  const INT * Face_Connectivity(size_t elmt_index, size_t face_index) const;

  // Block description access functions:

  const INT * Connectivity() const { return conn; }  // 1-offset connectivity
  const INT * Connectivity(size_t elmt_index) const; // 1-offset connectivity

  std::string Give_Connectivity(size_t & num_e,    // Moves connectivity matrix
                                size_t & npe,      // to conn pointer and sets
                                INT *& recv_conn); // its own to null.

  // Misc:

  int Check_State() const;

  void Display_Stats(std::ostream & /*s*/ = std::cout) const;
  void Display(std::ostream & /*s*/ = std::cout) const;

private:
  Exo_Block(const Exo_Block &);                   // Not written.
  const Exo_Block & operator=(const Exo_Block &); // Not written.

  void entity_load_params() override;

  /**
   * Read the face connectivity of this "NFACED" block and build from it both the per-element
   * face lists and the synthesized per-element node lists. Called by Load_Connectivity().
   */
  std::string load_faces();

  EXOTYPE exodus_type() const override;
  const char * label() const override { return "Element Block"; }
  const char * short_label() const override { return "block"; }

  std::string elmt_type;
  int         num_nodes_per_elmt;
  bool        is_nsided;
  bool        is_nfaced;

  // The number of faces summed over an "NFACED" block, which is what Exodus reports as its
  // num_faces_per_entry; zero for any other block type.
  int total_faces;

  INT * conn; // Array; holds a matrix, num_elmts by num_nodes_per_elmt.

  // Index into conn of the first node of each element, plus a trailing total, so that element e
  // occupies conn[conn_offset[e], conn_offset[e+1]). Filled in for "NSIDED" blocks, whose elements
  // have differing node counts, and for "NFACED" blocks, where it indexes the node list
  // synthesized from the element's faces; a regular block indexes conn by a fixed stride instead.
  std::vector<size_t> conn_offset;

  // The faces of an "NFACED" block, flattened: the 1-offset node ids of local face f of element e
  // occupy face_conn[face_node_offset[i], face_node_offset[i+1]) for i = face_offset[e] + f. As
  // with conn_offset, each offset array carries a trailing total.
  std::vector<INT>    face_conn;
  std::vector<size_t> face_node_offset;
  std::vector<size_t> face_offset;

  friend class ExoII_Read<INT>;
};

#endif
