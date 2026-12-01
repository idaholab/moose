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

#include "ED_SystemInterface.h" // for SystemInterface, interface
#include "exo_block.h"
#include "libmesh/exodusII.h" // for ex_block, etc
#include "smart_assert.h"     // for SMART_ASSERT
#include "stringx.h"          // for no_case_equals
#include <algorithm>          // for sort, unique, copy
#include <cstdlib>            // for exit, nullptr
#include <iostream>           // for operator<<, endl, ostream, etc
#include <numeric>            // for partial_sum
#include <string>             // for string, char_traits
#include <vector>

template <typename INT>
Exo_Block<INT>::Exo_Block()
  : Exo_Entity(),
    num_nodes_per_elmt(-1),
    is_nsided(false),
    is_nfaced(false),
    num_faces_per_elmt(0),
    conn(nullptr)
{
}

template <typename INT>
Exo_Block<INT>::Exo_Block(int file_id, size_t exo_block_id)
  : Exo_Entity(file_id, exo_block_id),
    num_nodes_per_elmt(-1),
    is_nsided(false),
    is_nfaced(false),
    num_faces_per_elmt(0),
    conn(nullptr)
{
  SMART_ASSERT(file_id >= 0);
  SMART_ASSERT((int)exo_block_id > EX_INVALID_ID);

  initialize(file_id, exo_block_id);
}

template <typename INT>
Exo_Block<INT>::Exo_Block(int file_id, size_t id, const char * type, size_t num_e, size_t num_npe)
  : Exo_Entity(file_id, id, num_e),
    elmt_type(type),
    num_nodes_per_elmt(num_npe),
    is_nsided(no_case_equals(elmt_type, "nsided")),
    is_nfaced(no_case_equals(elmt_type, "nfaced")),
    num_faces_per_elmt(0),
    conn(nullptr)
{
  SMART_ASSERT(id > 0);
  SMART_ASSERT(elmt_type != "");
  SMART_ASSERT(num_npe > 0);
}

template <typename INT>
Exo_Block<INT>::~Exo_Block()
{
  if (conn)
  {
    delete[] conn;
  }
}

template <typename INT>
EXOTYPE
Exo_Block<INT>::exodus_type() const
{
  return EX_ELEM_BLOCK;
}

template <typename INT>
void
Exo_Block<INT>::entity_load_params()
{
  int num_attr;
  ex_block block{};
  block.id = id_;
  block.type = EX_ELEM_BLOCK;
  int err = ex_get_block_param(fileId, &block);

  if (err < 0)
  {
    ERROR("Exo_Block<INT>::Load_Block_Params(): Failed to get element"
          << " block parameters!  Aborting...\n");
    exit(1);
  }

  numEntity = block.num_entry;
  num_nodes_per_elmt = block.num_nodes_per_entry;
  num_attr = block.num_attribute;
  elmt_type = block.topology;
  // For an "NSIDED" block, num_nodes_per_entry above is the total over the block rather than a
  // per-element stride; the per-element counts come from ex_get_entity_count_per_polyhedra().
  is_nsided = no_case_equals(elmt_type, "nsided");

  // An "NFACED" block stores faces instead of nodes: its num_nodes_per_entry is zero and its
  // connectivity is a list of face ids into the file's face blocks. Both the per-element face
  // counts and the per-face node counts come from ex_get_entity_count_per_polyhedra().
  is_nfaced = no_case_equals(elmt_type, "nfaced");
  // Exodus reports -1 rather than 0 for an absent "extended" count in some versions.
  num_faces_per_elmt = is_nfaced && block.num_faces_per_entry > 0 ? block.num_faces_per_entry : 0;

  if (num_nodes_per_elmt < 0 || num_attr < 0)
  {
    ERROR("Exo_Block<INT>::Load_Block_Params(): Data appears corrupt for"
          << " block " << id_ << "(id=" << id_ << ")!\n"
          << "\tnum elmts = " << numEntity << '\n'
          << "\tnum nodes per elmt = " << num_nodes_per_elmt << '\n'
          << "\tnum attributes = " << num_attr << '\n'
          << " ... Aborting...\n");
    exit(1);
  }
}

template <typename INT>
std::string
Exo_Block<INT>::Load_Connectivity()
{
  SMART_ASSERT(Check_State());

  if (fileId < 0)
  {
    return "ERROR:  Invalid file id!";
  }
  if (id_ == EX_INVALID_ID)
  {
    return "ERROR:  Must initialize block parameters first!";
  }
  if (conn)
  {
    delete[] conn;
  }
  conn = nullptr;
  conn_offset.clear();
  face_conn.clear();
  face_node_offset.clear();
  face_offset.clear();

  // An "NFACED" block has no node connectivity of its own to read; its nodes are those of the
  // faces its connectivity refers to.
  if (is_nfaced)
  {
    if (numEntity && num_faces_per_elmt)
    {
      return load_faces();
    }
    return "";
  }

  if (numEntity && num_nodes_per_elmt)
  {
    // For an "NSIDED" block num_nodes_per_elmt is already the total over the block, so it is the
    // full connectivity length; for a regular block it is the per-element stride.
    conn = new INT[is_nsided ? num_nodes_per_elmt : numEntity * num_nodes_per_elmt];
    SMART_ASSERT(conn != nullptr);

    int err = ex_get_conn(fileId, EX_ELEM_BLOCK, id_, conn, nullptr, nullptr);
    if (err < 0)
    {
      ERROR("Exo_Block<INT>::Load_Connectivity(): Call to ex_get_conn"
            << " returned error value!  Block id = " << id_ << '\n'
            << "Aborting...\n");
      exit(1);
    }
    else if (err > 0)
    {
      std::ostringstream oss;
      oss << "WARNING:  Number " << err << " returned from call to ex_get_conn()";
      return oss.str();
    }

    if (is_nsided)
    {
      std::vector<int> node_counts(numEntity);
      err = ex_get_entity_count_per_polyhedra(fileId, EX_ELEM_BLOCK, id_, node_counts.data());
      if (err < 0)
      {
        ERROR("Exo_Block<INT>::Load_Connectivity(): Call to"
              << " ex_get_entity_count_per_polyhedra returned error value!  Block id = " << id_
              << '\n'
              << "Aborting...\n");
        exit(1);
      }

      // Exclusive prefix sum of the per-element node counts, with a trailing total.
      conn_offset.resize(numEntity + 1);
      conn_offset[0] = 0;
      std::partial_sum(node_counts.begin(), node_counts.end(), conn_offset.begin() + 1);

      // The per-element counts and the block total come from separate Exodus arrays, and every
      // access below indexes conn through the offsets derived from the former, so a disagreement
      // would silently read out of bounds.
      if (conn_offset[numEntity] != static_cast<size_t>(num_nodes_per_elmt))
      {
        ERROR("Exo_Block<INT>::Load_Connectivity(): Block id = "
              << id_ << " node counts sum to " << conn_offset[numEntity]
              << ", but the block declares " << num_nodes_per_elmt << " nodes!\n"
              << "Aborting...\n");
        exit(1);
      }
    }
  }

  return "";
}

template <typename INT>
std::string
Exo_Block<INT>::load_faces()
{
  SMART_ASSERT(is_nfaced);
  SMART_ASSERT(numEntity > 0 && num_faces_per_elmt > 0);

  // The connectivity of an "NFACED" block is a list of face ids, not node ids, and Exodus returns
  // it through the elem_face_conn argument of ex_get_conn().
  std::vector<INT> elmt_faces(num_faces_per_elmt);
  int err = ex_get_conn(fileId, EX_ELEM_BLOCK, id_, nullptr, nullptr, elmt_faces.data());
  if (err < 0)
  {
    ERROR("Exo_Block<INT>::load_faces(): Call to ex_get_conn returned error"
          << " value!  Block id = " << id_ << '\n'
          << "Aborting...\n");
    exit(1);
  }

  // Number of faces of each element of this block.
  std::vector<int> elmt_face_counts(numEntity);
  err = ex_get_entity_count_per_polyhedra(fileId, EX_ELEM_BLOCK, id_, elmt_face_counts.data());
  if (err < 0)
  {
    ERROR("Exo_Block<INT>::load_faces(): Call to"
          << " ex_get_entity_count_per_polyhedra returned error value!  Block id = " << id_ << '\n'
          << "Aborting...\n");
    exit(1);
  }

  // Exclusive prefix sum of the per-element face counts, with a trailing total.
  face_offset.resize(numEntity + 1);
  face_offset[0] = 0;
  std::partial_sum(elmt_face_counts.begin(), elmt_face_counts.end(), face_offset.begin() + 1);

  // The per-element counts and the block total come from separate Exodus arrays, and the face
  // lists below are indexed through the offsets derived from the former, so a disagreement would
  // silently read out of bounds.
  if (face_offset[numEntity] != static_cast<size_t>(num_faces_per_elmt))
  {
    ERROR("Exo_Block<INT>::load_faces(): Block id = "
          << id_ << " face counts sum to " << face_offset[numEntity] << ", but the block declares "
          << num_faces_per_elmt << " faces!\n"
          << "Aborting...\n");
    exit(1);
  }

  // Gather the node lists of every face in the file's face blocks, indexed by the 1-offset face id
  // that an element's connectivity refers to. Face ids are global across the face blocks, in block
  // order, so concatenating the blocks in that order reproduces the numbering.
  std::vector<std::vector<INT>> file_faces;
  {
    const int num_face_blk = ex_inquire_int(fileId, EX_INQ_FACE_BLK);
    if (num_face_blk <= 0)
    {
      ERROR("Exo_Block<INT>::load_faces(): Block id = "
            << id_ << " is NFACED, but the file has no face blocks!\n"
            << "Aborting...\n");
      exit(1);
    }

    // ex_get_ids() writes ids sized to the file's integer mode, which is what INT tracks.
    std::vector<INT> face_blk_ids(num_face_blk);
    err = ex_get_ids(fileId, EX_FACE_BLOCK, face_blk_ids.data());
    if (err < 0)
    {
      ERROR("Exo_Block<INT>::load_faces(): Call to ex_get_ids returned error"
            << " value for the face blocks!\n"
            << "Aborting...\n");
      exit(1);
    }

    for (const auto face_blk_id : face_blk_ids)
    {
      ex_block face_block{};
      face_block.id = face_blk_id;
      face_block.type = EX_FACE_BLOCK;
      err = ex_get_block_param(fileId, &face_block);
      if (err < 0)
      {
        ERROR("Exo_Block<INT>::load_faces(): Failed to get parameters of face"
              << " block " << face_blk_id << "!\n"
              << "Aborting...\n");
        exit(1);
      }

      if (face_block.num_entry == 0)
      {
        continue;
      }

      // A face block of a polyhedral mesh is itself "NSIDED", so its num_nodes_per_entry is the
      // total over the block and its per-face node counts come from the polyhedra count array.
      if (!no_case_equals(std::string(face_block.topology), "nsided"))
      {
        ERROR("Exo_Block<INT>::load_faces(): Face block "
              << face_blk_id << " has element type " << face_block.topology
              << ", but only NSIDED face blocks are supported!\n"
              << "Aborting...\n");
        exit(1);
      }

      std::vector<int> face_node_counts(face_block.num_entry);
      err = ex_get_entity_count_per_polyhedra(
          fileId, EX_FACE_BLOCK, face_blk_id, face_node_counts.data());
      if (err < 0)
      {
        ERROR("Exo_Block<INT>::load_faces(): Call to"
              << " ex_get_entity_count_per_polyhedra returned error value!  Face block = "
              << face_blk_id << '\n'
              << "Aborting...\n");
        exit(1);
      }

      std::vector<INT> block_face_conn(face_block.num_nodes_per_entry);
      err = ex_get_conn(fileId, EX_FACE_BLOCK, face_blk_id, block_face_conn.data(), nullptr,
                        nullptr);
      if (err < 0)
      {
        ERROR("Exo_Block<INT>::load_faces(): Call to ex_get_conn returned"
              << " error value!  Face block = " << face_blk_id << '\n'
              << "Aborting...\n");
        exit(1);
      }

      size_t offset = 0;
      for (const auto count : face_node_counts)
      {
        // The per-face counts and the block total come from separate Exodus arrays, so check the
        // running sum before slicing the connectivity with it.
        if (offset + count > block_face_conn.size())
        {
          ERROR("Exo_Block<INT>::load_faces(): Face block "
                << face_blk_id << " declares " << face_block.num_nodes_per_entry
                << " nodes, but its per-face node counts sum past that!\n"
                << "Aborting...\n");
          exit(1);
        }
        file_faces.emplace_back(block_face_conn.begin() + offset,
                                block_face_conn.begin() + offset + count);
        offset += count;
      }
    }
  }

  // Flatten the faces of this block's elements, in element order, out of the file-wide face list.
  face_node_offset.push_back(0);
  for (size_t elem = 0; elem < numEntity; ++elem)
  {
    for (size_t f = face_offset[elem]; f < face_offset[elem + 1]; ++f)
    {
      const INT face_id = elmt_faces[f];
      if (face_id < 1 || static_cast<size_t>(face_id) > file_faces.size())
      {
        ERROR("Exo_Block<INT>::load_faces(): Block id = "
              << id_ << ", local element " << elem + 1 << " refers to face " << face_id
              << ", but the file's face blocks hold " << file_faces.size() << " faces!\n"
              << "Aborting...\n");
        exit(1);
      }

      const auto & face_nodes = file_faces[face_id - 1];
      face_conn.insert(face_conn.end(), face_nodes.begin(), face_nodes.end());
      face_node_offset.push_back(face_conn.size());
    }
  }

  // Synthesize a node list per element, so that Connectivity() and Num_Nodes_per_Elmt() work on a
  // polyhedron block the way they do on any other: the nodes of an element are the distinct nodes
  // of its faces. Element matching in map.C averages these into a centroid, so the list is sorted
  // to keep it independent of the order the faces happen to be stored in.
  conn = new INT[face_conn.size()];
  conn_offset.resize(numEntity + 1);
  conn_offset[0] = 0;
  std::vector<INT> elmt_nodes;
  for (size_t elem = 0; elem < numEntity; ++elem)
  {
    elmt_nodes.assign(face_conn.begin() + face_node_offset[face_offset[elem]],
                      face_conn.begin() + face_node_offset[face_offset[elem + 1]]);
    std::sort(elmt_nodes.begin(), elmt_nodes.end());
    elmt_nodes.erase(std::unique(elmt_nodes.begin(), elmt_nodes.end()), elmt_nodes.end());

    std::copy(elmt_nodes.begin(), elmt_nodes.end(), conn + conn_offset[elem]);
    conn_offset[elem + 1] = conn_offset[elem] + elmt_nodes.size();
  }

  return "";
}

template <typename INT>
std::string
Exo_Block<INT>::Free_Connectivity()
{
  SMART_ASSERT(Check_State());
  if (conn)
  {
    delete[] conn;
  }
  conn = nullptr;
  conn_offset.clear();
  face_conn.clear();
  face_node_offset.clear();
  face_offset.clear();
  return "";
}

template <typename INT>
const INT *
Exo_Block<INT>::Connectivity(size_t elmt_index) const
{
  SMART_ASSERT(Check_State());

  if (!conn || elmt_index >= numEntity)
  {
    return nullptr;
  }

  return &conn[conn_offset.empty() ? elmt_index * num_nodes_per_elmt : conn_offset[elmt_index]];
}

template <typename INT>
size_t
Exo_Block<INT>::Num_Nodes_per_Elmt(size_t elmt_index) const
{
  SMART_ASSERT(Check_State());
  SMART_ASSERT(elmt_index < numEntity);

  if (!is_nsided && !is_nfaced)
  {
    return num_nodes_per_elmt;
  }

  // The offsets are only built by Load_Connectivity(), so the per-element counts of a polygon or
  // polyhedron block are not known until its connectivity has been read.
  SMART_ASSERT(!conn_offset.empty());
  return conn_offset[elmt_index + 1] - conn_offset[elmt_index];
}

template <typename INT>
size_t
Exo_Block<INT>::Num_Faces_per_Elmt(size_t elmt_index) const
{
  SMART_ASSERT(Check_State());
  SMART_ASSERT(is_nfaced);
  SMART_ASSERT(elmt_index < numEntity);
  SMART_ASSERT(!face_offset.empty());

  return face_offset[elmt_index + 1] - face_offset[elmt_index];
}

template <typename INT>
size_t
Exo_Block<INT>::Num_Nodes_per_Face(size_t elmt_index, size_t face_index) const
{
  SMART_ASSERT(face_index < Num_Faces_per_Elmt(elmt_index));

  const size_t face = face_offset[elmt_index] + face_index;
  return face_node_offset[face + 1] - face_node_offset[face];
}

template <typename INT>
const INT *
Exo_Block<INT>::Face_Connectivity(size_t elmt_index, size_t face_index) const
{
  SMART_ASSERT(face_index < Num_Faces_per_Elmt(elmt_index));

  return &face_conn[face_node_offset[face_offset[elmt_index] + face_index]];
}

template <typename INT>
std::string
Exo_Block<INT>::Give_Connectivity(size_t & num_e, size_t & npe, INT *& recv_conn)
{
  if (num_nodes_per_elmt < 0)
  {
    return "ERROR:  Connectivity parameters have not been determined!";
  }
  num_e = numEntity;
  npe = num_nodes_per_elmt;
  recv_conn = conn;

  conn = nullptr; // Transfers responsibility of deleting to the receiving pointer.

  return "";
}

template <typename INT>
int
Exo_Block<INT>::Check_State() const
{
  SMART_ASSERT(id_ >= EX_INVALID_ID);
  SMART_ASSERT(!(id_ == EX_INVALID_ID && elmt_type != ""));
  SMART_ASSERT(!(id_ == EX_INVALID_ID && num_nodes_per_elmt >= 0));
  SMART_ASSERT(!(id_ == EX_INVALID_ID && conn));

  // An "NFACED" block has a zero num_nodes_per_elmt, since Exodus counts its faces rather than
  // its nodes, yet it still has a connectivity synthesized from its faces.
  SMART_ASSERT(!(conn && (numEntity == 0 || (num_nodes_per_elmt <= 0 && !is_nfaced))));

  return 1;
}

template <typename INT>
void
Exo_Block<INT>::Display_Stats(std::ostream & s) const
{
  s << "Exo_Block<INT>::Display()  block id = " << id_ << '\n'
    << "                  element type = " << elmt_type << '\n'
    << "               number of elmts = " << numEntity << '\n'
    << "      number of nodes per elmt = " << num_nodes_per_elmt << '\n'
    << "          number of attributes = " << attr_count() << '\n'
    << "           number of variables = " << var_count() << '\n';
}

template <typename INT>
void
Exo_Block<INT>::Display(std::ostream & s) const
{
  SMART_ASSERT(Check_State());

  s << "Exo_Block<INT>::Display()  block id = " << id_ << '\n'
    << "                  element type = " << elmt_type << '\n'
    << "               number of elmts = " << numEntity << '\n'
    << "      number of nodes per elmt = " << num_nodes_per_elmt << '\n'
    << "          number of attributes = " << attr_count() << '\n'
    << "           number of variables = " << var_count() << '\n';

  if (conn)
  {
    s << "       connectivity = ";
    for (size_t e = 0; e < numEntity; ++e)
    {
      if (e != 0)
      {
        s << "                      ";
      }
      s << "(" << (e + 1) << ") ";
      const INT * elmt_conn = Connectivity(e);
      for (size_t n = 0; n < Num_Nodes_per_Elmt(e); ++n)
      {
        s << elmt_conn[n] << " ";
      }
      s << '\n';
    }
  }
}

template class Exo_Block<int>;
template class Exo_Block<int64_t>;
