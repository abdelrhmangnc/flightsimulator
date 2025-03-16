#include <Types.h>
#include <Tensor.h>
#include <Allocator.h>
#include <Array.h>
#pragma once
namespace Eureka
{
    template <typename T>
    class Matrix : Base::Tensor<T>, public Base::Array<T>
    {
    public:
        Matrix(const uint64 r, const uint64 c) : Base::Array<T>(r,c)
        {
            zeros();
        }
        void zeros()
        {
            for (uint64 i = 0; i < this->sz; i++)
            {
                this->v[i] = this->zero;
            }
        }
        void ones()
        {
            for (uint64 i = 0; i < this->sz; i++)
            {
                this->v[i] = this->one;
            }
        }
        void eye()
        {
            if (this->get_nrows()!= this->get_ncols())
            {
                throw std::out_of_range("Matrix: for I matrix setting, the get_nrows() must equal the coloumns");
            }

            zeros();
            for (uint64 i = 0; i < this->get_nrows(); i++)
            {
                Base::Array<T>(i, i) = this->one;
            }
        }
        
        void transposed()
        {
            static T temp = this->zero;
            for (uint32_t i = 0; i < this->get_nrows(); ++i)
            {
                for (uint32_t j = i + 1; j < this->get_ncols(); ++j)
                {
                    temp = this->get(i,j);
                    this->get(i, j) = this->get(j, i);
                    this->get(j, i) = temp;
                }
            }
        }
        
        Matrix<T> transpose() const
        {
            Matrix<T> m_t(this->get_ncols(), this->get_nrows());
            m_t.copy(*this);
            return m_t;
        }
        void get_QR(Matrix<T>& Q, Matrix<T>& R)
        {
            Matrix<T>& A(*this);
            Q.zeros();
            R.zeros();
            Matrix<T> U(A);
            Matrix<T> V(A);
            bool success = true;
        
            for (uint32_t k = 0U; (k < this->get_nrows() && success); k++)
            {
                vector<T> v(this->get_nrows());
                v = A.get_column(k);
                vector<T> v_(v);
                for (uint32_t j = 1U; (j <= k); j++)
                {
                    vector<T> Qj(Q.get_column(j - 1));
                    v -= (Qj * (v_.dot(Qj)));
                }
                v.normalize();
                Q.set_column(k, v);
            }
            for (uint32_t k = 0U; (k < this->get_nrows() && success); k++)
            {
                for (uint32_t j = k; j < this->get_ncols(); j++)
                {
                    R.set(k, j, A.get_column(j).dot(Q.get_column(k)));
                }
            }
        }
        //void invert_upper_diagonal(Matrix<T>& Ainv)
        //{
        //    Matrix<T>& A(*this);
        //    Ainv.zeros();
        //    // Invert the diagonal elements
        //    for (uint32_t i = 0U; i < this->get_nrows(); i++)
        //    {
        //        Ainv(i, i) = 1 / A(i, i);
        //    }
        //    // Invert the off-diagonal elements
        //    for (int32_t j = 1; j < this->get_nrows(); j++)
        //        for (int32_t i = j - 1; i >= 0; i--)
        //        {
        //            T sum = 0;
        //            for (int32_t k = i + 1; k <= j; k++)
        //            {
        //                sum = sum + A(i, k) * Ainv(k, j);
        //            }
        //            Ainv(i, j) = -sum / A(i, i);
        //        }
        //}
    };
}